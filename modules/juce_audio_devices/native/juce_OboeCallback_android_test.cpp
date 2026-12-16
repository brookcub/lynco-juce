/* Exercises the production Oboe callback with deterministic streams. No device is opened. */

namespace juce
{
class OboeCallbackTests final : public UnitTest
{
public:
    OboeCallbackTests() : UnitTest ("Oboe callback timing", "Android audio hardware") {}

    void runTest() override
    {
        if (! MessageManager::existsAndIsCurrentThread())
            return;

        OboeAudioIODevice::OboeStream::testOpen = [] (const oboe::AudioStreamBuilder& builder)
        {
            return std::make_shared<Stream> (builder);
        };
        checkCallback<float>();
        checkCallback<int16>();
        OboeAudioIODevice::OboeStream::testOpen = nullptr;
    }

private:
    class Stream final : public oboe::AudioStream
    {
    public:
        explicit Stream (const oboe::AudioStreamBuilder& builder) : AudioStream (builder)
        {
            mFramesPerBurst = 240;
            mBufferCapacityInFrames = 480;
            mFramesRead = 1000;
            mFramesWritten = 1000;
        }
        oboe::Result requestStart() override { return oboe::Result::OK; }
        oboe::Result requestPause() override { return oboe::Result::OK; }
        oboe::Result requestStop() override { return oboe::Result::OK; }
        oboe::Result requestFlush() override { return oboe::Result::OK; }
        oboe::Result close() override { return oboe::Result::OK; }
        oboe::StreamState getState() override { return oboe::StreamState::Started; }
        oboe::Result waitForStateChange (oboe::StreamState, oboe::StreamState* next, int64_t) override
        { *next = getState(); return oboe::Result::OK; }
        bool isXRunCountSupported() const override { return false; }
        oboe::AudioApi getAudioApi() const override { return oboe::AudioApi::AAudio; }
        void updateFramesWritten() override {}
        void updateFramesRead() override {}
        oboe::Result getTimestamp (clockid_t, int64_t* position, int64_t* time) override
        {
            ++timestampCalls;
            if (timestampResult != oboe::Result::OK) return timestampResult;
            if (position != nullptr) *position = 1240;
            if (time != nullptr) *time = 0; // Zero is a valid native observation.
            return oboe::Result::OK;
        }
        oboe::ResultWithValue<double> calculateLatencyMillis() override
        {
            ++latencyCalls;
            return timestampResult == oboe::Result::OK ? oboe::ResultWithValue<double> (20.0)
                                                       : oboe::ResultWithValue<double> (timestampResult);
        }
        oboe::ResultWithValue<int32_t> read (void* data, int32_t frames, int64_t timeout) override
        {
            jassert (timeout == 0);
            ignoreUnused (timeout);
            ++readCalls;
            if (readLimit < 0) return oboe::Result::ErrorDisconnected;
            const auto received = jmin (frames, readLimit);
            zeromem (data, (size_t) received * (size_t) getBytesPerFrame());
            mFramesRead += received;
            return oboe::ResultWithValue<int32_t> (received);
        }
        void setFramePosition (int64_t position) { mFramesWritten = mFramesRead = position; }
        int readLimit = 240, timestampCalls = 0, latencyCalls = 0, readCalls = 0;
        oboe::Result timestampResult = oboe::Result::OK;
    };

    class Client final : public AudioIODeviceCallback
    {
    public:
        void audioDeviceAboutToStart (AudioIODevice*) override {}
        void audioDeviceStopped() override {}
        void audioDeviceIOCallbackWithContext (const float* const* inputs, int channels,
                                               float* const* outputs, int outputChannels, int frames,
                                               const AudioIODeviceCallbackContext& context) override
        {
            ++calls;
            inputTime = context.inputStream != nullptr ? std::optional (*context.inputStream) : std::nullopt;
            outputTime = context.outputStream != nullptr ? std::optional (*context.outputStream) : std::nullopt;
            for (int channel = 0; channel < channels; ++channel)
                for (int frame = 0; frame < frames; ++frame)
                    silent = silent && inputs[channel][frame] == 0.0f;
            for (int channel = 0; channel < outputChannels; ++channel)
                std::fill_n (outputs[channel], frames, 0.0f);
        }
        int calls = 0;
        bool silent = true;
        std::optional<AudioIODeviceTimestamp> inputTime, outputTime;
    };

    template <typename Session>
    void checkLatencyArithmetic (Session& session, Stream& output)
    {
        beginTest ("Unrepresentable latency observations are unavailable without integer overflow");
        constexpr auto maximum = std::numeric_limits<int64_t>::max();
        constexpr auto minimum = std::numeric_limits<int64_t>::min();
        for (const auto app : { int64_t (1000), maximum })
            for (const auto hardware : { minimum, maximum })
                for (const auto time : { minimum, maximum })
                {
                    output.setFramePosition (app);
                    expectEquals (session.getLatencyFor (&output, hardware, time), -1);
                }
        // A large absolute frame origin is harmless when the difference is small.
        output.setFramePosition (maximum);
        const auto now = session.getCurrentTimeNanos();
        const auto latency = session.getLatencyFor (&output, maximum - 48000, now);
        expect (latency > 47000 && latency <= 48000);
        output.setFramePosition (1000);
    }

    template <typename SampleType>
    void checkCallback()
    {
        for (const auto modern : { false, true })
            for (const auto channels : { 0, 1, 2 })
                for (const auto timestampResult : { oboe::Result::OK, oboe::Result::ErrorInvalidState,
                                                    oboe::Result::ErrorUnimplemented })
                    for (const auto received : { 240 })
                    {
                        beginTest (String (modern ? "API 30+" : "API 29") + " channels=" + String (channels)
                                   + " read=" + String (received) + " timestamp=" + getOboeString (timestampResult)
                                   + (std::is_same_v<SampleType, float> ? " float" : " int16"));
                        OboeAudioIODevice owner ("Callback regression", -1, { 48000 }, channels, -1, { 48000 }, 2);
                        OboeAudioIODevice::OboeSessionImpl<SampleType> session (owner, -1, -1, channels, 2, 48000, 240, modern);
                        Client client;
                        owner.callback.set (&client);
                        const auto input = session.inputStream != nullptr
                            ? std::static_pointer_cast<Stream> (session.inputStream->getNativeStream()) : nullptr;
                        const auto output = std::static_pointer_cast<Stream> (session.outputStream->getNativeStream());
                        output->timestampResult = timestampResult;
                        if (input != nullptr)
                        {
                            input->timestampResult = timestampResult;
                            input->readLimit = received;
                        }
                        session.start();
                        // Count only queries made inside the actual callback, not setup.
                        for (const auto& stream : { input, output })
                            if (stream != nullptr) stream->timestampCalls = stream->latencyCalls = 0;
                        std::array<SampleType, 480> audio {};
                        expect (session.onAudioReady (output.get(), audio.data(), 240) == oboe::DataCallbackResult::Continue);
                        expectEquals (client.calls, 1);
                        expect (client.silent);
                        for (const auto& stream : { input, output })
                            if (stream != nullptr)
                            {
                                expectEquals (stream->timestampCalls, modern ? 1 : 0);
                                expectEquals (stream->latencyCalls, 0);
                            }
                        expect (client.outputTime.has_value() == (modern && timestampResult == oboe::Result::OK));
                        expect (client.inputTime.has_value() == (modern && timestampResult == oboe::Result::OK
                                                                 && channels != 0 && received > 0));
                        if (client.inputTime)
                        {
                            expect (client.inputTime->sampleOffset == 240);
                            expect (client.inputTime->timeNs == 0);
                        }
                        if (modern && channels == 2 && received == 240 && timestampResult == oboe::Result::OK)
                        {
                            input->timestampResult = output->timestampResult = oboe::Result::ErrorInvalidState;
                            session.onAudioReady (output.get(), audio.data(), 240);
                            expect (! client.inputTime && ! client.outputTime);
                            expectEquals (session.getInputLatencyInSamples(), -1);
                            expectEquals (session.getOutputLatencyInSamples(), -1);
                            expectEquals (input->timestampCalls, 2);
                            expectEquals (output->timestampCalls, 2);
                            expectEquals (input->latencyCalls + output->latencyCalls, 0);
                        }
                        if (! modern || timestampResult != oboe::Result::OK)
                        {
                            expectEquals (session.getOutputLatencyInSamples(), -1);
                            if (input != nullptr) expectEquals (session.getInputLatencyInSamples(), -1);
                        }
                        if (modern && channels == 0 && timestampResult == oboe::Result::OK)
                            checkLatencyArithmetic (session, *output);
                        session.stop();
                        owner.callback.set (nullptr);
                    }
    }
};

static OboeCallbackTests oboeCallbackTests;
} // namespace juce
