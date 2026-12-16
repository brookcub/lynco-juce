/*
  ==============================================================================

   This file is part of the JUCE framework.
   Copyright (c) Raw Material Software Limited

   JUCE is an open source framework subject to commercial or open source
   licensing.

   By downloading, installing, or using the JUCE framework, or combining the
   JUCE framework with any other source code, object code, content or any other
   copyrightable work, you agree to the terms of the JUCE End User Licence
   Agreement, and all incorporated terms including the JUCE Privacy Policy and
   the JUCE Website Terms of Service, as applicable, which will bind you. If you
   do not agree to the terms of these agreements, we will not license the JUCE
   framework to you, and you must discontinue the installation or download
   process and cease use of the JUCE framework.

   JUCE End User Licence Agreement: https://juce.com/legal/juce-8-licence/
   JUCE Privacy Policy: https://juce.com/juce-privacy-policy
   JUCE Website Terms of Service: https://juce.com/juce-website-terms-of-service/

   Or:

   You may also use this code under the terms of the AGPLv3:
   https://www.gnu.org/licenses/agpl-3.0.en.html

   THE JUCE FRAMEWORK IS PROVIDED "AS IS" WITHOUT ANY WARRANTY, AND ALL
   WARRANTIES, WHETHER EXPRESSED OR IMPLIED, INCLUDING WARRANTY OF
   MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE, ARE DISCLAIMED.

  ==============================================================================
*/

namespace juce
{

class AudioIODevice;

/**
    One native device timestamp: the time at which one sample of a stream passed the
    reference point its source names, and where that sample is relative to the
    callback's buffer.

    timeNs is in nanoseconds on the clock and origin of Time::getHighResolutionTicks()
    (QueryPerformanceCounter on Windows, mach_absolute_time on Apple, CLOCK_MONOTONIC on
    Android and Linux), converted from the native value by an exact unit conversion (for
    ASIO, plus a clock-origin offset measured once when the device starts and again after
    the driver reports a clock-source change, with a 32-bit millisecond clock's wrap
    unwrapped exactly; for JACK on a CLOCK_MONOTONIC_RAW server, plus CLOCK_MONOTONIC -
    CLOCK_MONOTONIC_RAW as read in the same callback). WASAPI reports QPC times in 100 ns
    units, which Windows rounds from the QPC count when the QPC frequency is not 10 MHz:
    up to 100 ns of rounding that is the OS's, not the conversion's. It is what the OS or
    driver reported, with no latency, smoothing or rate correction. Zero is a valid time.

    sampleOffset is the timestamped sample's position minus the position of the first
    sample of the callback's buffer, in sample frames (not interleaved values): negative
    means before the buffer, zero its first sample, positive after its start. A real
    sample after leading padding can have a positive offset; padding is never timestamped.

    The one adjustment a backend may make is when sample-rate conversion puts the native
    position x between two application samples: the position becomes the nearest sample,
    n = floor (x + 1/2), and the time moves by (n - x) samples at the application sample
    rate, which is never more than half a sample period. It is applied once.

    @tags{Audio}
*/
struct AudioIODeviceTimestamp
{
    int64_t timeNs = 0;
    int64_t sampleOffset = 0;

    /** The native source's own qualifications of this reading, as a combination of the
        flags below. A reading that the source marks invalid without a value is absent.
    */
    uint32_t nativeFlags = 0;

    enum : uint32_t
    {
        nativeDiscontinuity   = 1u << 0, /**< The source marked a data discontinuity or reset. */
        nativeTimestampError  = 1u << 1, /**< The source marked this time as erroneous. */
        nativeReducedAccuracy = 1u << 2  /**< The source marked this reading as less accurate. */
    };
};

/**
    Additional information that may be passed to the AudioIODeviceCallback.

    Each role pointer is nullptr when there is no observation for this callback, and
    otherwise points to one native observation for that role's stream. nullptr is the
    only absence marker. Each backend's sources:

    | Backend                | inputStream                                       | outputStream                                       | processingCycle           |
    |------------------------|---------------------------------------------------|----------------------------------------------------|---------------------------|
    | CoreAudio, one device  | inInputTime: the buffer's first frame acquired    | inOutputTime: the buffer's first frame to be       | -                         |
    |                        | from the hardware (observation)                   | passed to the hardware (prediction)                |                           |
    | CoreAudio, combined    | the input device's inInputTime                    | the output device's inOutputTime, at the frame it  | -                         |
    |                        |                                                   | read from the FIFO (prediction)                    |                           |
    | iOS                    | -                                                 | -                                                  | the render timestamp, at  |
    |                        |                                                   |                                                    | offset 0, with no capture |
    |                        |                                                   |                                                    | or presentation claim     |
    | WASAPI                 | GetBuffer: the capture time of the first frame of | IAudioClock::GetPosition: the frame playing at the | -                         |
    |                        | the packet holding the callback's first real      | reported time (observation)                        |                           |
    |                        | sample (observation)                              |                                                    |                           |
    | Oboe (AAudio, API 30+) | getTimestamp: a frame entering the pipeline       | getTimestamp: a frame leaving the pipeline         | -                         |
    | ASIO                   | -                                                 | -                                                  | the buffer switch's       |
    |                        |                                                   |                                                    | (samplePosition,          |
    |                        |                                                   |                                                    | systemTime) pair, at that |
    |                        |                                                   |                                                    | position's offset from    |
    |                        |                                                   |                                                    | the block's start: 0 for  |
    |                        |                                                   |                                                    | its own pair, -blockSize  |
    |                        |                                                   |                                                    | for the previous one's    |
    | ALSA                   | snd_pcm_status: the hardware pointer's position   | snd_pcm_status: the hardware pointer's position at | -                         |
    |                        | at its last update, with that update's tstamp     | its last update, with that update's tstamp         |                           |
    |                        | (ring/DMA reference)                              | (ring/DMA reference)                               |                           |
    | JACK                   | -                                                 | -                                                  | jack_get_cycle_times: the |
    |                        |                                                   |                                                    | current cycle's start, at |
    |                        |                                                   |                                                    | offset 0 (prediction)     |
    | all others             | -                                                 | -                                                  | -                         |

    An observation never crosses a stop: audioDeviceAboutToStart and audioDeviceStopped
    delimit the run that a role's sample positions belong to.

    @tags{Audio}
*/
struct AudioIODeviceCallbackContext
{
    /** If the host provides this information, this field will be set to point to
        an integer holding the current value; otherwise, this will be nullptr.
    */
    const uint64_t* hostTimeNs = nullptr;

    /** A time at the source's input capture or pipeline reference point, for a sample
        of the input stream. Not necessarily when the signal left the ADC.
    */
    const AudioIODeviceTimestamp* inputStream = nullptr;

    /** A time at the source's playback or presentation reference point, for a sample of
        the output stream: an observed position or a native prediction, per source.
    */
    const AudioIODeviceTimestamp* outputStream = nullptr;

    /** The native time of the processing cycle this callback belongs to, with no claim
        about capture or presentation.
    */
    const AudioIODeviceTimestamp* processingCycle = nullptr;

    /** Frames containing captured input, in callback coordinates [start, end).
        An absent range means unknown coverage; an empty range means no captured
        input. Device-declared silence is captured input; padding is not.
        Coverage is independent of timestamp availability and applies to all input channels.
    */
    std::optional<Range<int>> inputRange = std::nullopt;

    enum InputFlags : uint32_t
    {
        inputReadError     = 1u << 0,
        inputDiscontinuity = 1u << 1
    };

    /** A read failure in this block, or input correspondence lost before or within it.
        Splitting retains read failures but reports the discontinuity only in its first child.
        Reporting is backend-dependent; clear flags do not establish uninterrupted capture.
    */
    uint32_t inputFlags = 0;
    /** A known output discontinuity, with the possibly affected rendered frames relative to
        this callback. Usually the preceding native block [-N, 0); it may be empty if no block
        preceded the loss. The whole extent survives splitting, reported in the first child only.
        Missing means no reported loss, not confirmed delivery. Timestamp availability is separate.
    */
    std::optional<Range<int>> outputDiscontinuity = std::nullopt;
};

//==============================================================================
/**
    One of these is passed to an AudioIODevice object to stream the audio data
    in and out.

    The AudioIODevice will repeatedly call this class's audioDeviceIOCallbackWithContext()
    method on its own high-priority audio thread, when it needs to send or receive
    the next block of data.

    @see AudioIODevice, AudioDeviceManager

    @tags{Audio}
*/
class JUCE_API  AudioIODeviceCallback
{
public:
    /** Destructor. */
    virtual ~AudioIODeviceCallback()  = default;

    /** Processes a block of incoming and outgoing audio data.

        The subclass's implementation should use the incoming audio for whatever
        purposes it needs to, and must fill all the output channels with the next
        block of output data before returning.

        The channel data is arranged with the same array indices as the channel name
        array returned by AudioIODevice::getOutputChannelNames(), but those channels
        that aren't specified in AudioIODevice::open() will have a null pointer for their
        associated channel, so remember to check for this.

        @param inputChannelData     a set of arrays containing the audio data for each
                                    incoming channel - this data is valid until the function
                                    returns. There will be one channel of data for each input
                                    channel that was enabled when the audio device was opened
                                    (see AudioIODevice::open())
        @param numInputChannels     the number of pointers to channel data in the
                                    inputChannelData array.
        @param outputChannelData    a set of arrays which need to be filled with the data
                                    that should be sent to each outgoing channel of the device.
                                    There will be one channel of data for each output channel
                                    that was enabled when the audio device was opened (see
                                    AudioIODevice::open())
                                    The initial contents of the array is undefined, so the
                                    callback function must fill all the channels with zeros if
                                    its output is silence. Failing to do this could cause quite
                                    an unpleasant noise!
        @param numOutputChannels    the number of pointers to channel data in the
                                    outputChannelData array.
        @param numSamples           the number of samples in each channel of the input and
                                    output arrays. The number of samples will depend on the
                                    audio device's buffer size and will usually remain constant,
                                    although this isn't guaranteed. For example, on Android,
                                    on devices which support it, Android will chop up your audio
                                    processing into several smaller callbacks to ensure higher audio
                                    performance. So make sure your code can cope with reasonable
                                    changes in the buffer size from one callback to the next.
        @param context              Additional information that may be passed to the
                                    AudioIODeviceCallback.
    */
    virtual void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                                   int numInputChannels,
                                                   float* const* outputChannelData,
                                                   int numOutputChannels,
                                                   int numSamples,
                                                   const AudioIODeviceCallbackContext& context);

    /** Called to indicate that the device is about to start calling back.

        This will be called just before the audio callbacks begin, either when this
        callback has just been added to an audio device, or after the device has been
        restarted because of a sample-rate or block-size change.

        You can use this opportunity to find out the sample rate and block size
        that the device is going to use by calling the AudioIODevice::getCurrentSampleRate()
        and AudioIODevice::getCurrentBufferSizeSamples() on the supplied pointer.

        @param device       the audio IO device that will be used to drive the callback.
                            Note that if you're going to store this this pointer, it is
                            only valid until the next time that audioDeviceStopped is called.
    */
    virtual void audioDeviceAboutToStart (AudioIODevice* device) = 0;

    /** Called to indicate that the device has stopped. */
    virtual void audioDeviceStopped() = 0;

    /** This can be overridden to be told if the device generates an error while operating.
        Be aware that this could be called by any thread! And not all devices perform
        this callback.
    */
    virtual void audioDeviceError (const String& errorMessage);
};

//==============================================================================
/**
    Base class for an audio device with synchronised input and output channels.

    Subclasses of this are used to implement different protocols such as DirectSound,
    ASIO, CoreAudio, etc.

    To create one of these, you'll need to use the AudioIODeviceType class - see the
    documentation for that class for more info.

    For an easier way of managing audio devices and their settings, have a look at the
    AudioDeviceManager class.

    @see AudioIODeviceType, AudioDeviceManager

    @tags{Audio}
*/
class JUCE_API  AudioIODevice
{
public:
    /** Destructor. */
    virtual ~AudioIODevice();

    //==============================================================================
    /** Returns the device's name, (as set in the constructor). */
    const String& getName() const noexcept                          { return name; }

    /** Returns the type of the device.

        E.g. "CoreAudio", "ASIO", etc. - this comes from the AudioIODeviceType that created it.
    */
    const String& getTypeName() const noexcept                      { return typeName; }

    //==============================================================================
    /** Returns the names of all the available output channels on this device.
        To find out which of these are currently in use, call getActiveOutputChannels().
    */
    virtual StringArray getOutputChannelNames() = 0;

    /** Returns the names of all the available input channels on this device.
        To find out which of these are currently in use, call getActiveInputChannels().
    */
    virtual StringArray getInputChannelNames() = 0;

    //==============================================================================
    /** For devices that support a default layout, returns the channels that are enabled in the
        default layout.

        Returns nullopt if the device doesn't supply a default layout.
    */
    virtual std::optional<BigInteger> getDefaultOutputChannels() const { return {}; }

    /** For devices that support a default layout, returns the channels that are enabled in the
        default layout.

        Returns nullopt if the device doesn't supply a default layout.
    */
    virtual std::optional<BigInteger> getDefaultInputChannels()  const { return {}; }

    //==============================================================================
    /** Returns the set of sample-rates this device supports.
        @see getCurrentSampleRate
    */
    virtual Array<double> getAvailableSampleRates() = 0;

    /** Returns the set of buffer sizes that are available.
        @see getCurrentBufferSizeSamples, getDefaultBufferSize
    */
    virtual Array<int> getAvailableBufferSizes() = 0;

    /** Returns the default buffer-size to use.
        @returns a number of samples
        @see getAvailableBufferSizes
    */
    virtual int getDefaultBufferSize() = 0;

    //==============================================================================
    /** Tries to open the device ready to play.

        @param inputChannels        a BigInteger in which a set bit indicates that the corresponding
                                    input channel should be enabled
        @param outputChannels       a BigInteger in which a set bit indicates that the corresponding
                                    output channel should be enabled
        @param sampleRate           the sample rate to try to use - to find out which rates are
                                    available, see getAvailableSampleRates()
        @param bufferSizeSamples    the size of i/o buffer to use - to find out the available buffer
                                    sizes, see getAvailableBufferSizes()
        @returns    an error description if there's a problem, or an empty string if it succeeds in
                    opening the device
        @see close
    */
    virtual String open (const BigInteger& inputChannels,
                         const BigInteger& outputChannels,
                         double sampleRate,
                         int bufferSizeSamples) = 0;

    /** Closes and releases the device if it's open. */
    virtual void close() = 0;

    /** Returns true if the device is still open.

        A device might spontaneously close itself if something goes wrong, so this checks if
        it's still open.
    */
    virtual bool isOpen() = 0;

    /** Starts the device actually playing.

        This must be called after the device has been opened.

        @param callback     the callback to use for streaming the data.
        @see AudioIODeviceCallback, open
    */
    virtual void start (AudioIODeviceCallback* callback) = 0;

    /** Stops the device playing.

        Once a device has been started, this will stop it. Any pending calls to the
        callback class will be flushed before this method returns.
    */
    virtual void stop() = 0;

    /** Returns true if the device is still calling back.

        The device might mysteriously stop, so this checks whether it's
        still playing.
    */
    virtual bool isPlaying() = 0;

    /** Returns the last error that happened if anything went wrong. */
    virtual String getLastError() = 0;

    //==============================================================================
    /** Returns the buffer size that the device is currently using.

        If the device isn't actually open, this value doesn't really mean much.
    */
    virtual int getCurrentBufferSizeSamples() = 0;

    /** Returns the sample rate that the device is currently using.

        If the device isn't actually open, this value doesn't really mean much.
    */
    virtual double getCurrentSampleRate() = 0;

    /** Returns the device's current physical bit-depth.

        If the device isn't actually open, this value doesn't really mean much.
    */
    virtual int getCurrentBitDepth() = 0;

    /** Returns a mask showing which of the available output channels are currently
        enabled.
        @see getOutputChannelNames
    */
    virtual BigInteger getActiveOutputChannels() const = 0;

    /** Returns a mask showing which of the available input channels are currently
        enabled.
        @see getInputChannelNames
    */
    virtual BigInteger getActiveInputChannels() const = 0;

    /** Returns the device's output latency.

        This is the delay in samples between a callback getting a block of data, and
        that data actually getting played.
    */
    virtual int getOutputLatencyInSamples() = 0;

    /** Returns the device's input latency.

        This is the delay in samples between some audio actually arriving at the soundcard,
        and the callback getting passed this block of data.
    */
    virtual int getInputLatencyInSamples() = 0;

    /** Returns the workgroup for this device. */
    virtual AudioWorkgroup getWorkgroup() const { return {}; }

    //==============================================================================
    /** True if this device can show a pop-up control panel for editing its settings.

        This is generally just true of ASIO devices. If true, you can call showControlPanel()
        to display it.
    */
    virtual bool hasControlPanel() const;

    /** Shows a device-specific control panel if there is one.

        This should only be called for devices which return true from hasControlPanel().
    */
    virtual bool showControlPanel();

    /** On devices which support it, this allows automatic gain control or other
        mic processing to be disabled.
        If the device doesn't support this operation, it'll return false.
    */
    virtual bool setAudioPreprocessingEnabled (bool shouldBeEnabled);

    //==============================================================================
    /** Returns the number of under- or over runs reported by the OS since
        playback/recording has started.

        This number may be different than determining the Xrun count manually (by
        measuring the time spent in the audio callback) as the OS may be doing
        some buffering internally - especially on mobile devices.

        Returns -1 if playback/recording has not started yet or if getting the underrun
        count is not supported for this device (Android SDK 23 and lower).
    */
    virtual int getXRunCount() const noexcept;

    //==============================================================================
protected:
    /** Creates a device, setting its name and type member variables. */
    AudioIODevice (const String& deviceName,
                   const String& typeName);

    /** @internal */
    String name, typeName;
};

} // namespace juce
