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

#if JUCE_LINUX || JUCE_BSD || JUCE_MAC

#include <csignal>
#include <sys/resource.h>
#include <sys/stat.h>

namespace juce
{

class FileWriteFailureTests final : public UnitTest
{
public:
    FileWriteFailureTests()
        : UnitTest ("File write failures", UnitTestCategories::files)
    {}

    void runTest() override
    {
        const auto folder = File::getSpecialLocation (File::tempDirectory)
                                .getChildFile ("JUCE write failures " + Uuid().toString());
        expect (folder.createDirectory());
        const auto file = folder.getChildFile ("file");
        const auto numFiles = [&] { return folder.getNumberOfChildFiles (File::findFilesAndDirectories); };

        beginTest ("A stream that lost data in the middle says so, even if later writes succeed");
        {
            FileOutputStream out (file, 100);
            const String block (String::repeatedString ("x", 60));

            {
                const FullDisk full (50);
                expect (out.write (block.toRawUTF8(), 60));
                expect (! out.write (block.toRawUTF8(), 60));
            }

            out.write (block.toRawUTF8(), 60);
            out.flush();
            expect (out.getStatus().failed());
        }

        beginTest ("A stream reports data that was lost as it was flushed");
        {
            expect (file.deleteFile());
            FileOutputStream out (file);
            const FullDisk full (5);
            expect (out.write ("0123456789", 10));
            out.flush();
            expect (out.getStatus().failed());
        }

        beginTest ("A full disk leaves the old file in place");
        {
            const String longText (String::repeatedString ("new ", 25)), veryLongText (String::repeatedString ("new ", 10000));

            for (const auto& text : { longText, veryLongText })
            {
                const auto size = text.getNumBytesAsUTF8();
                const FullDisk full (size - 1);
                expect (! file.replaceWithData (text.toRawUTF8(), size));
                expect (! file.replaceWithText (text));
                expect (! file.getSiblingFile ("other").appendText (text));
                expect (file.getSiblingFile ("other").deleteFile());
            }

            expect (file.replaceWithText ("old"));
            const FullDisk full (50);
            expect (! file.replaceWithData (longText.toRawUTF8(), 100));
            expect (! file.replaceWithText (longText));
            expect (! XmlElement (longText.removeCharacters (" ")).writeTo (file));
            expectEquals (file.loadFileAsString(), String ("old"));
            expectEquals (numFiles(), 1);
        }

        beginTest ("Empty and ordinary text is still written");
        {
            expect (file.replaceWithText ("text\n"));
            expect (file.appendText ("more"));
            expectEquals (file.loadFileAsString(), String ("text\r\nmore"));
            expect (file.replaceWithText ({}));
            expect (file.existsAsFile());
            expectEquals (file.getSize(), (int64) 0);
        }

        beginTest ("A replacement that fails leaves the old file in place");
        {
            const auto unmovable = folder.getChildFile ("folder");
            expect (unmovable.getChildFile ("inside").create());
            expect (file.replaceWithText ("new"));
            expect (! file.replaceFileIn (unmovable));
            expect (unmovable.getChildFile ("inside").existsAsFile());
            expectEquals (file.loadFileAsString(), String ("new"));
            expect (unmovable.deleteRecursively());
        }

       #if JUCE_LINUX
        const File otherFileSystem ("/dev/shm");

        if (areOnDifferentFileSystems (folder, otherFileSystem))
        {
            beginTest ("A replacement from another file system leaves the old file or puts in the whole new one");

            const TemporaryFile source (otherFileSystem.getChildFile ("JUCE write failures " + Uuid().toString()));
            const String newText (String::repeatedString ("new ", 5000));
            expect (source.getFile().replaceWithText (newText));
            expect (file.replaceWithText ("old"));

            for (const auto limit : { (size_t) 0, (size_t) 100, newText.getNumBytesAsUTF8() - 1 })
            {
                const FullDisk full (limit);
                expect (! source.getFile().replaceFileIn (file));
                expectEquals (file.loadFileAsString(), String ("old"));
            }

            expectEquals (numFiles(), 1);
            expect (source.getFile().replaceFileIn (file));
            expect (file.loadFileAsString() == newText);
            expect (! source.getFile().exists());
            expectEquals (numFiles(), 1);
        }
       #endif

        expect (folder.deleteRecursively());
    }

private:
    // Past the given size the system cuts a write to any file short, as a full disk does.
    struct FullDisk
    {
        explicit FullDisk (size_t size)
        {
            getrlimit (RLIMIT_FSIZE, &before);
            auto full = before;
            full.rlim_cur = (rlim_t) size;
            setrlimit (RLIMIT_FSIZE, &full);
        }

        ~FullDisk()
        {
            setrlimit (RLIMIT_FSIZE, &before);
            std::signal (SIGXFSZ, handler);
        }

        rlimit before{};
        void (*handler) (int) = std::signal (SIGXFSZ, SIG_IGN);

        JUCE_DECLARE_NON_COPYABLE (FullDisk)
    };

   #if JUCE_LINUX
    static bool areOnDifferentFileSystems (const File& a, const File& b)
    {
        struct stat infoA{}, infoB{};
        return b.hasWriteAccess()
                && stat (a.getFullPathName().toRawUTF8(), &infoA) == 0
                && stat (b.getFullPathName().toRawUTF8(), &infoB) == 0
                && infoA.st_dev != infoB.st_dev;
    }
   #endif
};

static FileWriteFailureTests fileWriteFailureTests;

} // namespace juce

#endif
