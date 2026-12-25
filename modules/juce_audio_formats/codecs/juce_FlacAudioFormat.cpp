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

#if JUCE_USE_FLAC

}

#if defined _WIN32 && !defined __CYGWIN__
 #include <io.h>
#else
 #include <unistd.h>
#endif

#if defined _MSC_VER || defined __BORLANDC__ || defined __MINGW32__
 #include <sys/types.h> /* for off_t */
#endif

#if HAVE_INTTYPES_H
 #define __STDC_FORMAT_MACROS
 #include <inttypes.h>
#endif

#if defined _MSC_VER || defined __MINGW32__ || defined __CYGWIN__ || defined __EMX__
 #include <io.h> /* for _setmode(), chmod() */
 #include <fcntl.h> /* for _O_BINARY */
#else
 #include <unistd.h> /* for chown(), unlink() */
#endif

#if defined _MSC_VER || defined __BORLANDC__ || defined __MINGW32__
 #if defined __BORLANDC__
  #include <utime.h> /* for utime() */
 #else
  #include <sys/utime.h> /* for utime() */
 #endif
#else
 #include <sys/types.h> /* some flavors of BSD (like OS X) require this to get time_t */
 #include <utime.h> /* for utime() */
#endif

#if defined _MSC_VER
 #if _MSC_VER >= 1600
  #include <stdint.h>
 #else
  #include <limits.h>
 #endif
#endif

#ifdef _WIN32
 #include <stdio.h>
 #include <sys/stat.h>
 #include <stdarg.h>
 #include <windows.h>
#endif

#ifdef DEBUG
 #include <assert.h>
#endif

#include <stdlib.h>
#include <stdio.h>

namespace juce
{

namespace FlacNamespace
{
#if JUCE_INCLUDE_FLAC_CODE || ! defined (JUCE_INCLUDE_FLAC_CODE)

 #undef PACKAGE_VERSION
 #define PACKAGE_VERSION "1.4.3"

 #define FLAC__NO_DLL 1

 JUCE_BEGIN_IGNORE_WARNINGS_MSVC (4267 4127 4244 4996 4100 4701 4702 4013 4133 4206 4312 4505 4365 4005 4334 181 111 6340 6308 6297 6001 6320)
 #if ! JUCE_MSVC
  #define HAVE_LROUND 1
 #endif

 #if JUCE_MAC
  #define FLAC__SYS_DARWIN 1
 #endif

 #ifndef SIZE_MAX
  #define SIZE_MAX 0xffffffff
 #endif

 JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wconversion",
                                      "-Wdeprecated-register",
                                      "-Wfloat-equal",
                                      "-Wimplicit-fallthrough",
                                      "-Wlanguage-extension-token",
                                      "-Wredundant-decls",
                                      "-Wshadow",
                                      "-Wsign-conversion",
                                      "-Wswitch-default",
                                      "-Wswitch-enum",
                                      "-Wzero-as-null-pointer-constant")

 #if JUCE_INTEL
  #if JUCE_32BIT
   #define FLAC__CPU_IA32 1
  #endif
  #if JUCE_64BIT
   #define FLAC__CPU_X86_64 1
  #endif
  #define FLAC__HAS_X86INTRIN 1
 #endif

 #if JUCE_ARM && JUCE_64BIT
  #define FLAC__CPU_ARM64 1

  #if JUCE_USE_ARM_NEON
    #define FLAC__HAS_NEONINTRIN 1
    #define FLAC__HAS_A64NEONINTRIN 1
  #endif
 #endif

 #define flac_max jmax
 #define flac_min jmin

 #pragma push_macro ("DEBUG")
 #pragma push_macro ("NDEBUG")
 #undef  DEBUG  // (some flac code dumps debug trace if the app defines this macro)

 #ifndef NDEBUG
  #define NDEBUG // (some flac code prints cpu info if this isn't defined)
 #endif

 #include "flac/all.h"
 #include "flac/libFLAC/bitmath.c"
 #include "flac/libFLAC/bitreader.c"
 #include "flac/libFLAC/bitwriter.c"
 #include "flac/libFLAC/cpu.c"
 #include "flac/libFLAC/crc.c"
 #include "flac/libFLAC/fixed.c"
 #include "flac/libFLAC/float.c"
 #include "flac/libFLAC/format.c"
 #include "flac/libFLAC/lpc_flac.c"
 #include "flac/libFLAC/lpc_intrin_neon.c"
 #include "flac/libFLAC/md5.c"
 #include "flac/libFLAC/memory.c"
 #include "flac/libFLAC/stream_decoder.c"
 #include "flac/libFLAC/stream_encoder.c"
 #include "flac/libFLAC/stream_encoder_framing.c"
 #include "flac/libFLAC/window_flac.c"

 #pragma pop_macro ("DEBUG")
 #pragma pop_macro ("NDEBUG")

 #undef PACKAGE_VERSION

 JUCE_END_IGNORE_WARNINGS_GCC_LIKE
 JUCE_END_IGNORE_WARNINGS_MSVC

#else
 #include <FLAC/all.h>
#endif
}

#undef max
#undef min

//==============================================================================
static const char* const flacFormatName = "FLAC file";

template <typename Item>
auto emptyRange (Item item) { return Range<Item>::emptyRange (item); }

//==============================================================================
class FlacReader final : public AudioFormatReader
{
public:
    FlacReader (InputStream* in)  : AudioFormatReader (in, flacFormatName)
    {
        lengthInSamples = 0;
        decoder = FlacNamespace::FLAC__stream_decoder_new();

        ok = FLAC__stream_decoder_init_stream (decoder,
                                               readCallback_, seekCallback_, tellCallback_, lengthCallback_,
                                               eofCallback_, writeCallback_, metadataCallback_, errorCallback_,
                                               this) == FlacNamespace::FLAC__STREAM_DECODER_INIT_STATUS_OK;

        if (ok)
        {
            FLAC__stream_decoder_process_until_end_of_metadata (decoder);
            FLAC__stream_decoder_get_decode_position (decoder, &firstFramePosition);

            if (lengthInSamples == 0 && sampleRate > 0)
            {
                // the length hasn't been stored in the metadata, so we'll need to
                // work it out the length the hard way, by scanning the whole file
                scanningForLength = true;
                FLAC__stream_decoder_process_until_end_of_stream (decoder);
                scanningForLength = false;
                auto tempLength = lengthInSamples;

                FLAC__stream_decoder_reset (decoder);
                FLAC__stream_decoder_process_until_end_of_metadata (decoder);
                lengthInSamples = tempLength;
            }
        }
    }

    ~FlacReader() override
    {
        FlacNamespace::FLAC__stream_decoder_delete (decoder);
    }

    void useMetadata (const FlacNamespace::FLAC__StreamMetadata_StreamInfo& info)
    {
        sampleRate = info.sample_rate;
        bitsPerSample = info.bits_per_sample;
        lengthInSamples = (unsigned int) info.total_samples;
        numChannels = info.channels;

        reservoir.setSize ((int) numChannels, 2 * (int) info.max_blocksize, false, false, true);
    }

    bool readSamples (int* const* destSamples, int numDestChannels, int startOffsetInDestBuffer,
                      int64 startSampleInFile, int numSamples) override
    {
        if (! ok)
            return false;

        const auto end = jmin (startSampleInFile + numSamples, lengthInSamples);
        auto position = startSampleInFile;
        bool allSamplesRead = true;

        while (position < jmin (end, readableEnd))
        {
            if (position < missingStart || bufferedRange.getEnd() <= position)
                bufferNextFrameFrom (position);

            if (position < bufferedRange.getStart())
            {
                allSamplesRead = false;
                position = bufferedRange.getStart();
                continue;
            }

            const auto numToCopy = jmin (end, bufferedRange.getEnd()) - position;

            for (int i = jmin (numDestChannels, reservoir.getNumChannels()); --i >= 0;)
                if (destSamples[i] != nullptr)
                    memcpy (destSamples[i] + startOffsetInDestBuffer + (position - startSampleInFile),
                            reservoir.getReadPointer (i) + (position - bufferedRange.getStart()),
                            (size_t) numToCopy * sizeof (int));

            position += numToCopy;
        }

        return allSamplesRead && end <= position;
    }

    void useSamples (const FlacNamespace::FLAC__int32* const buffer[], int64 startSample, int numSamples)
    {
        if (scanningForLength)
        {
            lengthInSamples = jmax (lengthInSamples, startSample + numSamples);
        }
        else
        {
            if (numSamples > reservoir.getNumSamples())
                reservoir.setSize ((int) numChannels, numSamples, false, false, true);

            auto bitsToShift = 32 - bitsPerSample;

            for (int i = 0; i < (int) numChannels; ++i)
            {
                auto* src = buffer[i];
                int n = i;

                while (src == nullptr && n > 0)
                    src = buffer [--n];

                if (src != nullptr)
                {
                    auto* dest = reinterpret_cast<int*> (reservoir.getWritePointer (i));

                    for (int j = 0; j < numSamples; ++j)
                        dest[j] = src[j] << bitsToShift;
                }
            }

            // The decoder skips damaged frames, so this may not be the frame that was expected
            bufferedRange = Range<int64>::withStartAndLength (startSample, numSamples);
        }
    }

    //==============================================================================
    static FlacNamespace::FLAC__StreamDecoderReadStatus readCallback_ (const FlacNamespace::FLAC__StreamDecoder*, FlacNamespace::FLAC__byte buffer[], size_t* bytes, void* client_data)
    {
        *bytes = (size_t) static_cast<const FlacReader*> (client_data)->input->read (buffer, (int) *bytes);
        return FlacNamespace::FLAC__STREAM_DECODER_READ_STATUS_CONTINUE;
    }

    static FlacNamespace::FLAC__StreamDecoderSeekStatus seekCallback_ (const FlacNamespace::FLAC__StreamDecoder*, FlacNamespace::FLAC__uint64 absolute_byte_offset, void* client_data)
    {
        static_cast<const FlacReader*> (client_data)->input->setPosition ((int) absolute_byte_offset);
        return FlacNamespace::FLAC__STREAM_DECODER_SEEK_STATUS_OK;
    }

    static FlacNamespace::FLAC__StreamDecoderTellStatus tellCallback_ (const FlacNamespace::FLAC__StreamDecoder*, FlacNamespace::FLAC__uint64* absolute_byte_offset, void* client_data)
    {
        *absolute_byte_offset = (uint64) static_cast<const FlacReader*> (client_data)->input->getPosition();
        return FlacNamespace::FLAC__STREAM_DECODER_TELL_STATUS_OK;
    }

    static FlacNamespace::FLAC__StreamDecoderLengthStatus lengthCallback_ (const FlacNamespace::FLAC__StreamDecoder*, FlacNamespace::FLAC__uint64* stream_length, void* client_data)
    {
        *stream_length = (uint64) static_cast<const FlacReader*> (client_data)->input->getTotalLength();
        return FlacNamespace::FLAC__STREAM_DECODER_LENGTH_STATUS_OK;
    }

    static FlacNamespace::FLAC__bool eofCallback_ (const FlacNamespace::FLAC__StreamDecoder*, void* client_data)
    {
        return static_cast<const FlacReader*> (client_data)->input->isExhausted();
    }

    static FlacNamespace::FLAC__StreamDecoderWriteStatus writeCallback_ (const FlacNamespace::FLAC__StreamDecoder*,
                                                                         const FlacNamespace::FLAC__Frame* frame,
                                                                         const FlacNamespace::FLAC__int32* const buffer[],
                                                                         void* client_data)
    {
        auto& reader = *static_cast<FlacReader*> (client_data);

        // A frame that doesn't match the file's header can't be used, and one of the two is damaged
        if (frame->header.channels == reader.numChannels
            && frame->header.bits_per_sample == reader.bitsPerSample
            && frame->header.sample_rate == (uint32) reader.sampleRate)
            reader.useSamples (buffer, (int64) frame->header.number.sample_number, (int) frame->header.blocksize);

        return FlacNamespace::FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
    }

    static void metadataCallback_ (const FlacNamespace::FLAC__StreamDecoder*,
                                   const FlacNamespace::FLAC__StreamMetadata* metadata,
                                   void* client_data)
    {
        static_cast<FlacReader*> (client_data)->useMetadata (metadata->data.stream_info);
    }

    static void errorCallback_ (const FlacNamespace::FLAC__StreamDecoder*, FlacNamespace::FLAC__StreamDecoderErrorStatus, void*)
    {
    }

private:
    /*  Buffers the frame that holds this sample or, if that's damaged, the next good one.
        With no good frames left, the buffer is empty and positioned at the end of the file.
    */
    void bufferNextFrameFrom (int64 sample)
    {
        // Going a short way forwards doesn't need a seek, which not every stream can do
        if (sample < bufferedRange.getEnd() || bufferedRange.getEnd() + reservoir.getNumSamples() < sample)
            seekToOrBefore (sample);

        missingStart = bufferedRange.getStart();

        while (bufferedRange.getEnd() <= sample)
        {
            missingStart = bufferedRange.getEnd();
            bufferedRange = emptyRange (missingStart);
            FLAC__stream_decoder_process_single (decoder);
            const auto state = FLAC__stream_decoder_get_state (decoder);

            if (state == FlacNamespace::FLAC__STREAM_DECODER_END_OF_STREAM)
                readableEnd = missingStart;

            // In any other state, the decoder has no more frames
            if (state != FlacNamespace::FLAC__STREAM_DECODER_SEARCH_FOR_FRAME_SYNC)
                bufferedRange = emptyRange (lengthInSamples);
        }
    }

    void seekToOrBefore (int64 sample)
    {
        // The decoder can't seek into a damaged frame, so try further and further back
        for (int64 distance = 0; distance < sample; distance = jmax ((int64) 4096, distance * 2))
        {
            bufferedRange = emptyRange (lengthInSamples);

            if (FLAC__stream_decoder_seek_absolute (decoder, (FlacNamespace::FLAC__uint64) (sample - distance))
                && ! bufferedRange.isEmpty())
                return;

            // After a failed seek, the decoder refuses all further work until it is flushed
            FLAC__stream_decoder_flush (decoder);
        }

        input->setPosition ((int64) firstFramePosition);
        FLAC__stream_decoder_flush (decoder);
        bufferedRange = emptyRange ((int64) 0);
    }

    FlacNamespace::FLAC__StreamDecoder* decoder;
    FlacNamespace::FLAC__uint64 firstFramePosition = 0;
    AudioBuffer<float> reservoir;
    Range<int64> bufferedRange;
    int64 missingStart = 0; // Nothing between here and the start of bufferedRange can be decoded
    int64 readableEnd = std::numeric_limits<int64>::max(); // Where the file turned out to stop, if that's early
    bool ok = false, scanningForLength = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlacReader)
};


//==============================================================================
class FlacWriter final : public AudioFormatWriter
{
public:
    FlacWriter (OutputStream* out, double rate, uint32 numChans, uint32 bits, int qualityOptionIndex)
        : AudioFormatWriter (out, flacFormatName, rate, numChans, bits),
          streamStartPos (output != nullptr ? jmax (output->getPosition(), 0ll) : 0ll)
    {
        encoder = FlacNamespace::FLAC__stream_encoder_new();

        if (qualityOptionIndex > 0)
            FLAC__stream_encoder_set_compression_level (encoder, (uint32) jmin (8, qualityOptionIndex));

        FLAC__stream_encoder_set_do_mid_side_stereo (encoder, numChannels == 2);
        FLAC__stream_encoder_set_loose_mid_side_stereo (encoder, numChannels == 2);
        FLAC__stream_encoder_set_channels (encoder, numChannels);
        FLAC__stream_encoder_set_bits_per_sample (encoder, jmin ((unsigned int) 24, bitsPerSample));
        FLAC__stream_encoder_set_sample_rate (encoder, (unsigned int) sampleRate);
        FLAC__stream_encoder_set_blocksize (encoder, 0);
        FLAC__stream_encoder_set_do_escape_coding (encoder, true);

        ok = FLAC__stream_encoder_init_stream (encoder,
                                               encodeWriteCallback, encodeSeekCallback,
                                               encodeTellCallback, encodeMetadataCallback,
                                               this) == FlacNamespace::FLAC__STREAM_ENCODER_INIT_STATUS_OK;
    }

    ~FlacWriter() override
    {
        if (ok)
        {
            FlacNamespace::FLAC__stream_encoder_finish (encoder);
            output->flush();
        }
        else
        {
            output = nullptr; // to stop the base class deleting this, as it needs to be returned
                              // to the caller of createWriter()
        }

        FlacNamespace::FLAC__stream_encoder_delete (encoder);
    }

    //==============================================================================
    bool write (const int** samplesToWrite, int numSamples) override
    {
        if (! ok)
            return false;

        HeapBlock<int*> channels;
        HeapBlock<int> temp;
        auto bitsToShift = 32 - (int) bitsPerSample;

        if (bitsToShift > 0)
        {
            temp.malloc (numChannels * (size_t) numSamples);
            channels.calloc (numChannels + 1);

            for (unsigned int i = 0; i < numChannels; ++i)
            {
                if (samplesToWrite[i] == nullptr)
                    break;

                auto* destData = temp.get() + i * (size_t) numSamples;
                channels[i] = destData;

                for (int j = 0; j < numSamples; ++j)
                    destData[j] = (samplesToWrite[i][j] >> bitsToShift);
            }

            samplesToWrite = const_cast<const int**> (channels.get());
        }

        return FLAC__stream_encoder_process (encoder, (const FlacNamespace::FLAC__int32**) samplesToWrite, (unsigned) numSamples) != 0;
    }

    bool writeData (const void* const data, const int size) const
    {
        return output->write (data, (size_t) size);
    }

    static void packUint32 (FlacNamespace::FLAC__uint32 val, FlacNamespace::FLAC__byte* b, const int bytes)
    {
        b += bytes;

        for (int i = 0; i < bytes; ++i)
        {
            *(--b) = (FlacNamespace::FLAC__byte) (val & 0xff);
            val >>= 8;
        }
    }

    void writeMetaData (const FlacNamespace::FLAC__StreamMetadata* metadata)
    {
        using namespace FlacNamespace;
        auto& info = metadata->data.stream_info;

        unsigned char buffer[FLAC__STREAM_METADATA_STREAMINFO_LENGTH];
        const unsigned int channelsMinus1 = info.channels - 1;
        const unsigned int bitsMinus1 = info.bits_per_sample - 1;

        packUint32 (info.min_blocksize, buffer, 2);
        packUint32 (info.max_blocksize, buffer + 2, 2);
        packUint32 (info.min_framesize, buffer + 4, 3);
        packUint32 (info.max_framesize, buffer + 7, 3);
        buffer[10] = (uint8) ((info.sample_rate >> 12) & 0xff);
        buffer[11] = (uint8) ((info.sample_rate >> 4) & 0xff);
        buffer[12] = (uint8) (((info.sample_rate & 0x0f) << 4) | (channelsMinus1 << 1) | (bitsMinus1 >> 4));
        buffer[13] = (FLAC__byte) (((bitsMinus1 & 0x0f) << 4) | (unsigned int) ((info.total_samples >> 32) & 0x0f));
        packUint32 ((FLAC__uint32) info.total_samples, buffer + 14, 4);
        memcpy (buffer + 18, info.md5sum, 16);

        [[maybe_unused]] const bool seekOk = output->setPosition (streamStartPos + 4);

        // if this fails, you've given it an output stream that can't seek! It needs
        // to be able to seek back to write the header
        jassert (seekOk);

        output->writeIntBigEndian (FLAC__STREAM_METADATA_STREAMINFO_LENGTH);
        output->write (buffer, FLAC__STREAM_METADATA_STREAMINFO_LENGTH);
    }

    //==============================================================================
    static FlacNamespace::FLAC__StreamEncoderWriteStatus encodeWriteCallback (const FlacNamespace::FLAC__StreamEncoder*,
                                                                              const FlacNamespace::FLAC__byte buffer[],
                                                                              size_t bytes,
                                                                              unsigned int /*samples*/,
                                                                              unsigned int /*current_frame*/,
                                                                              void* client_data)
    {
        return static_cast<FlacWriter*> (client_data)->writeData (buffer, (int) bytes)
                ? FlacNamespace::FLAC__STREAM_ENCODER_WRITE_STATUS_OK
                : FlacNamespace::FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;
    }

    static FlacNamespace::FLAC__StreamEncoderSeekStatus encodeSeekCallback (const FlacNamespace::FLAC__StreamEncoder*, FlacNamespace::FLAC__uint64, void*)
    {
        return FlacNamespace::FLAC__STREAM_ENCODER_SEEK_STATUS_UNSUPPORTED;
    }

    static FlacNamespace::FLAC__StreamEncoderTellStatus encodeTellCallback (const FlacNamespace::FLAC__StreamEncoder*, FlacNamespace::FLAC__uint64* absolute_byte_offset, void* client_data)
    {
        if (client_data == nullptr)
            return FlacNamespace::FLAC__STREAM_ENCODER_TELL_STATUS_UNSUPPORTED;

        *absolute_byte_offset = (FlacNamespace::FLAC__uint64) static_cast<FlacWriter*> (client_data)->output->getPosition();
        return FlacNamespace::FLAC__STREAM_ENCODER_TELL_STATUS_OK;
    }

    static void encodeMetadataCallback (const FlacNamespace::FLAC__StreamEncoder*, const FlacNamespace::FLAC__StreamMetadata* metadata, void* client_data)
    {
        static_cast<FlacWriter*> (client_data)->writeMetaData (metadata);
    }

    bool ok = false;

private:
    FlacNamespace::FLAC__StreamEncoder* encoder;
    int64 streamStartPos;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlacWriter)
};


//==============================================================================
FlacAudioFormat::FlacAudioFormat()  : AudioFormat (flacFormatName, ".flac") {}
FlacAudioFormat::~FlacAudioFormat() {}

Array<int> FlacAudioFormat::getPossibleSampleRates()
{
    return { 8000, 11025, 12000, 16000, 22050, 32000, 44100, 48000,
             88200, 96000, 176400, 192000, 352800, 384000 };
}

Array<int> FlacAudioFormat::getPossibleBitDepths()
{
    return { 16, 24 };
}

bool FlacAudioFormat::canDoStereo()     { return true; }
bool FlacAudioFormat::canDoMono()       { return true; }
bool FlacAudioFormat::isCompressed()    { return true; }

AudioFormatReader* FlacAudioFormat::createReaderFor (InputStream* in, const bool deleteStreamIfOpeningFails)
{
    std::unique_ptr<FlacReader> r (new FlacReader (in));

    if (r->sampleRate > 0)
        return r.release();

    if (! deleteStreamIfOpeningFails)
        r->input = nullptr;

    return nullptr;
}

std::unique_ptr<AudioFormatWriter> FlacAudioFormat::createWriterFor (std::unique_ptr<OutputStream>& streamToWriteTo,
                                                                     const AudioFormatWriterOptions& options)
{
    if (streamToWriteTo == nullptr || ! getPossibleBitDepths().contains (options.getBitsPerSample()))
        return nullptr;

    auto writer = std::make_unique<FlacWriter> (std::exchange (streamToWriteTo, {}).release(),
                                                options.getSampleRate(),
                                                (uint32) options.getNumChannels(),
                                                (uint32) options.getBitsPerSample(),
                                                options.getQualityOptionIndex());

    if (! writer->ok)
        return nullptr;

    return writer;
}

StringArray FlacAudioFormat::getQualityOptions()
{
    return { "0 (Fastest)", "1", "2", "3", "4", "5 (Default)","6", "7", "8 (Highest quality)" };
}

#if JUCE_UNIT_TESTS

class FlacAudioFormatTests final : public UnitTest
{
public:
    FlacAudioFormatTests() : UnitTest ("FlacAudioFormat", UnitTestCategories::audio) {}

    void runTest() override
    {
        // Never near zero, so that silence can't be mistaken for the source audio
        auto random = getRandom();

        for (int i = 0; i < source.getNumSamples(); ++i)
            source.setSample (0, i, 0.1f + 0.8f * random.nextFloat());

        const auto encoded = encode (48000, source.getNumSamples());
        const auto numFrames = (source.getNumSamples() + frameSize - 1) / frameSize;

        beginTest ("Every frame of a valid file can be read, and the space after the end is silent");
        {
            auto reader = open (encoded);
            expect (findUnreadableFrames (*reader).isEmpty());

            AudioBuffer<float> padded (1, 2 * frameSize);
            expect (reader->read (&padded, 0, padded.getNumSamples(), source.getNumSamples() - frameSize, true, true));
            expect (matchesSource (padded, source.getNumSamples() - frameSize, frameSize));
            expectEquals (padded.getMagnitude (frameSize, frameSize), 0.0f);
        }

        beginTest ("A damaged frame fails to read, and everything around it can still be read");
        {
            auto firstFrame = encoded, middleFrame = encoded, foreignFrame = encoded;
            firstFrame[firstFrameByte] ^= 0x40;
            middleFrame[encoded.getSize() / 2] ^= 0x40;

            // An intact frame from a file with another sample rate
            const auto foreignStart = encode (48000, frameSize).getSize();
            const auto foreignEnd = encode (48000, 2 * frameSize).getSize();
            foreignFrame.copyFrom (&encode (44100, source.getNumSamples())[foreignStart], (int) foreignStart, foreignEnd - foreignStart);

            for (const auto& damaged : { firstFrame, middleFrame, foreignFrame })
            {
                auto reader = open (damaged);
                const auto unreadable = findUnreadableFrames (*reader);
                expectEquals (unreadable.size(), 1);

                const auto silence = Range<int>::withStartAndLength (unreadable[0] * frameSize, frameSize);

                for (const auto start : { 0, silence.getStart() + 1, silence.getEnd() - 1 })
                {
                    AudioBuffer<float> audio (1, source.getNumSamples() - start);
                    expect (! reader->read (&audio, 0, audio.getNumSamples(), start, true, true));
                    expect (matchesSource (audio, start, audio.getNumSamples(), silence));

                    float* channels[] { audio.getWritePointer (0) };
                    expect (! reader->read (channels, 1, start, audio.getNumSamples()));
                    expect (matchesSource (audio, start, audio.getNumSamples(), silence));
                }

                Range<float> levels;
                reader->readMaxLevels (silence.getStart(), 2 * frameSize, &levels, 1);
                expectWithinAbsoluteError (levels.getEnd(), source.getMagnitude (silence.getEnd(), frameSize), 1.0e-6f);
            }
        }

        beginTest ("Frames that don't match the file's header fail to read");
        {
            auto wrongChannels = encoded, wrongRate = encoded;
            wrongChannels[20] |= 0x0e;
            wrongRate[19] ^= 0x08;
            expectEquals (findUnreadableFrames (*open (wrongChannels)).size(), numFrames);
            expectEquals (findUnreadableFrames (*open (wrongRate)).size(), numFrames);
        }

        beginTest ("A stream that can't seek can be read from a short way in");
        {
            for (const auto start : { 1, 511, frameSize + 1 })
            {
                auto reader = rawToUniquePtr (FlacAudioFormat().createReaderFor (new ForwardOnlyStream (encoded, true), true));
                AudioBuffer<float> audio (1, source.getNumSamples() - start);
                expect (reader->read (&audio, 0, audio.getNumSamples(), start, true, true));
                expect (matchesSource (audio, start, audio.getNumSamples()));
            }
        }

        auto truncated = encoded;
        truncated.setSize (encoded.getSize() / 2);

        beginTest ("Frames missing from the end of a file fail to read, and are silent");
        {
            auto reader = open (truncated);
            expectEquals (reader->lengthInSamples, (int64) source.getNumSamples());

            const auto numMissing = findUnreadableFrames (*reader).size();
            expect (0 < numMissing && numMissing < numFrames);

            Range<float> levels { 1.0f, 2.0f };
            reader->readMaxLevels (source.getNumSamples() - frameSize, frameSize, &levels, 1);
            expect (levels == Range<float>());
        }

        beginTest ("Everything in an interrupted recording, which has no stored length, can be read");
        {
            // A recording that never finished has a zero in the header's 36-bit length
            truncated[21] &= (char) 0xf0;
            zeromem (&truncated[22], 4);

            auto reader = open (truncated);
            const auto length = reader->lengthInSamples;
            expect (0 < length && length < source.getNumSamples());
            expect (findUnreadableFrames (*reader).isEmpty());

            truncated[firstFrameByte] ^= 0x40;
            reader = open (truncated);
            expectEquals (reader->lengthInSamples, length);
            expect (findUnreadableFrames (*reader) == Array<int> { 0 });
        }
    }

private:
    struct ForwardOnlyStream final : public MemoryInputStream
    {
        using MemoryInputStream::MemoryInputStream;
        int64 getTotalLength() override    { return -1; }
        bool setPosition (int64) override  { return false; }
    };

    /*  Checks each frame that can be read against the source. Going backwards makes each read seek. */
    Array<int> findUnreadableFrames (AudioFormatReader& reader)
    {
        Array<int> unreadable;
        const auto length = (int) reader.lengthInSamples;

        for (auto index = (length - 1) / frameSize; index >= 0; --index)
        {
            const auto start = index * frameSize;
            AudioBuffer<float> frame (1, jmin (frameSize, length - start));

            if (reader.read (&frame, 0, frame.getNumSamples(), start, true, true))
            {
                expect (matchesSource (frame, start, frame.getNumSamples()));
            }
            else
            {
                expectEquals (frame.getMagnitude (0, frame.getNumSamples()), 0.0f);
                unreadable.add (index);
            }
        }

        return unreadable;
    }

    bool matchesSource (const AudioBuffer<float>& audio, int sourceStart, int numSamples, Range<int> silence = {}) const
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const auto expected = silence.contains (sourceStart + i) ? 0.0f : source.getSample (0, sourceStart + i);

            if (! approximatelyEqual (audio.getSample (0, i), expected, absoluteTolerance (1.0e-6f)))
                return false;
        }

        return true;
    }

    MemoryBlock encode (double sampleRate, int numSamples) const
    {
        MemoryBlock result;
        std::unique_ptr<OutputStream> stream = std::make_unique<MemoryOutputStream> (result, false);
        FlacAudioFormat().createWriterFor (stream, AudioFormatWriterOptions{}.withSampleRate (sampleRate)
                                                                             .withNumChannels (1)
                                                                             .withBitsPerSample (24)
                                                                             .withQualityOptionIndex (1))
                         ->writeFromAudioSampleBuffer (source, 0, numSamples);
        return result;
    }

    static std::unique_ptr<AudioFormatReader> open (const MemoryBlock& data)
    {
        return rawToUniquePtr (FlacAudioFormat().createReaderFor (new MemoryInputStream (data, true), true));
    }

    static constexpr int frameSize = 1152; // What libFLAC uses at quality 1
    static constexpr size_t firstFrameByte = 1000; // Past the metadata, and inside the first frame
    AudioBuffer<float> source { 1, 48000 };
};

static FlacAudioFormatTests flacAudioFormatTests;

#endif

#endif

} // namespace juce
