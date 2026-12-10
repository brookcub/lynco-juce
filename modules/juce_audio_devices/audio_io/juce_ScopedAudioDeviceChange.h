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

//==============================================================================
/**
    Keep one of these alive while an audio device is opened, closed or changed on a thread other
    than the message thread.

    The system's device notifications are handled on the message thread. They rescan the device
    lists, and can close, restart or replace the current device, so one that is handled during
    the change would use the AudioDeviceManager, its device types and its device at the same time
    as the other thread. While any ScopedAudioDeviceChange exists that handling waits. It runs on
    the message thread soon after the last one has gone, and nothing blocks in the meantime.

    Create it on the message thread before the change starts, so that no notification is being
    handled at that moment, and delete it after the change has finished. It covers every
    AudioDeviceManager in the process. It doesn't make the AudioDeviceManager thread-safe: your own
    code must still leave the manager alone during the change.

    AudioDeviceSelectorComponent::runDeviceChange does this for the changes it hands over.

    @see AudioDeviceManager, AudioDeviceSelectorComponent::runDeviceChange

    @tags{Audio}
*/
class JUCE_API  ScopedAudioDeviceChange
{
public:
    ScopedAudioDeviceChange() noexcept      { ++numActive; }
    ~ScopedAudioDeviceChange() noexcept     { --numActive; }

    /** Returns true while any ScopedAudioDeviceChange exists. */
    static bool isActive() noexcept         { return numActive > 0; }

private:
    static inline std::atomic<int> numActive { 0 };

    JUCE_DECLARE_NON_COPYABLE (ScopedAudioDeviceChange)
};

/** @internal

    Runs a notification handler again once no ScopedAudioDeviceChange exists. Start the handler
    with `if (postponed.postpone()) return;`.
*/
class AudioDeviceChangePostponer final : private Timer
{
public:
    explicit AudioDeviceChangePostponer (std::function<void()> handlerIn)  : handler (std::move (handlerIn)) {}
    ~AudioDeviceChangePostponer() override                                 { stopTimer(); }

    bool postpone()
    {
        if (! ScopedAudioDeviceChange::isActive())
            return false;

        startTimer (50);
        return true;
    }

private:
    void timerCallback() override
    {
        if (ScopedAudioDeviceChange::isActive())
            return;

        stopTimer();
        handler();
    }

    std::function<void()> handler;

    JUCE_DECLARE_NON_COPYABLE (AudioDeviceChangePostponer)
};

} // namespace juce
