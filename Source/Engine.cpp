#include "Engine.h"
#include <juce_cryptography/juce_cryptography.h>
#include <cmath>

#if defined (__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wshadow"
 #pragma GCC diagnostic ignored "-Wconversion"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
 #pragma GCC diagnostic ignored "-Wfloat-equal"
 #pragma GCC diagnostic ignored "-Wunused-parameter"
 #pragma GCC diagnostic ignored "-Wfloat-conversion"
 #pragma GCC diagnostic ignored "-Wimplicit-int-float-conversion"
 #pragma GCC diagnostic ignored "-Wunused-variable"
 #pragma GCC diagnostic ignored "-Wswitch-enum"
 #pragma GCC diagnostic ignored "-Wold-style-cast"
 #pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#endif
#include "../ThirdParty/signalsmith-stretch.h"
#if defined (__GNUC__)
 #pragma GCC diagnostic pop
#endif

namespace halo
{
#if JUCE_WINDOWS
static const char* kExe = ".exe";
static const char kPathSep = ';';
#else
static const char* kExe = "";
static const char kPathSep = ':';
#endif

// Everything comes from GitHub releases over https and has to match a SHA-256 before it's used.
// yt-dlp, deno and the windows ffmpeg are checked against the list each project publishes.
// ffmpeg-static (mac / linux) publishes no list, so that release is pinned and its hashes live here.
enum class Pack { raw, zip, gz };

struct ToolSpec
{
    const char* label;       // also the name findTool() looks for
    const char* url;
    const char* sumsUrl;     // published checksum list, or nullptr if pinned
    const char* assetName;
    Pack pack;
    std::vector<const char*> zipEntries; // suffixes inside the zip to extract
    const char* pinnedSha;
    float weight;            // share of the progress bar
};

#define HALO_YTDLP "https://github.com/yt-dlp/yt-dlp/releases/latest/download/"
#define HALO_DENO  "https://github.com/denoland/deno/releases/latest/download/"
#define HALO_FF    "https://github.com/eugeneware/ffmpeg-static/releases/download/b6.1.1/"

#define HALO_YTDLP_TOOL(asset) { "yt-dlp", HALO_YTDLP asset, HALO_YTDLP "SHA2-256SUMS", asset, Pack::raw, {}, nullptr, 0.25f }
#define HALO_DENO_TOOL(asset, exe) { "deno", HALO_DENO asset, HALO_DENO asset ".sha256sum", asset, Pack::zip, { exe }, nullptr, 0.35f }
#define HALO_FF_TOOL(tool, plat, sha) { tool, HALO_FF tool "-" plat ".gz", nullptr, tool "-" plat ".gz", Pack::gz, {}, sha, 0.2f }

static const std::vector<ToolSpec>& toolSpecs()
{
    static const std::vector<ToolSpec> specs {
   #if JUCE_WINDOWS
        HALO_YTDLP_TOOL ("yt-dlp.exe"),
        { "ffmpeg",
          "https://github.com/yt-dlp/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip",
          "https://github.com/yt-dlp/FFmpeg-Builds/releases/download/latest/checksums.sha256",
          "ffmpeg-master-latest-win64-gpl.zip", Pack::zip, { "/bin/ffmpeg.exe", "/bin/ffprobe.exe" }, nullptr, 1.0f },
        HALO_DENO_TOOL ("deno-x86_64-pc-windows-msvc.zip", "deno.exe"),
   #elif JUCE_MAC && JUCE_ARM
        HALO_YTDLP_TOOL ("yt-dlp_macos"),
        HALO_FF_TOOL ("ffmpeg",  "darwin-arm64", "8923876afa8db5585022d7860ec7e589af192f441c56793971276d450ed3bbfa"),
        HALO_FF_TOOL ("ffprobe", "darwin-arm64", "d986a8ec7b030899fe66a8a288ed809a3543338705a3ce178cfb85869c5d80be"),
        HALO_DENO_TOOL ("deno-aarch64-apple-darwin.zip", "deno"),
   #elif JUCE_MAC
        HALO_YTDLP_TOOL ("yt-dlp_macos"),
        HALO_FF_TOOL ("ffmpeg",  "darwin-x64", "929b375c1182d956c51f7ac25e0b2b0411fb01f6f407aa15c9758efeb4242106"),
        HALO_FF_TOOL ("ffprobe", "darwin-x64", "d4da574d6e2e197bd259b47d69cf262df9e312af24ad960444f6d806d3d4c186"),
        HALO_DENO_TOOL ("deno-x86_64-apple-darwin.zip", "deno"),
   #elif JUCE_ARM
        HALO_YTDLP_TOOL ("yt-dlp_linux_aarch64"),
        HALO_FF_TOOL ("ffmpeg",  "linux-arm64", "754a678672298bc68156adff58aa7385a592c2b30b1d0ae8750c45c915c4bac0"),
        HALO_FF_TOOL ("ffprobe", "linux-arm64", "2ab6aba60ee84412dff9188720703376cb4e7aaf7e0b5e43aa8249f2acae5bf8"),
        HALO_DENO_TOOL ("deno-aarch64-unknown-linux-gnu.zip", "deno"),
   #else
        HALO_YTDLP_TOOL ("yt-dlp_linux"),
        HALO_FF_TOOL ("ffmpeg",  "linux-x64", "bfe8a8fc511530457b528c48d77b5737527b504a3797a9bc4866aeca69c2dffa"),
        HALO_FF_TOOL ("ffprobe", "linux-x64", "25d9b6ccb05e3d9de9e04e31e2506d8dd7f9f0418981965ac6df12e8d3afd067"),
        HALO_DENO_TOOL ("deno-x86_64-unknown-linux-gnu.zip", "deno"),
   #endif
    };
    return specs;
}

Engine::Engine()
{
    formats.registerBasicFormats();
    libDir().createDirectory();
    exportDir().createDirectory();
    binDir().createDirectory();

    if (logFile().getSize() > 512 * 1024) logFile().deleteFile();
    log ("---- halosampler v" JucePlugin_VersionString " started");

    auto settings = juce::JSON::parse (rootDir().getChildFile ("settings.json"));
    if (auto* o = settings.getDynamicObject())
    {
        exportFormat = juce::jlimit (0, 2, (int) o->getProperty ("exportFormat"));
        bpmRange = juce::jlimit (0, 2, (int) o->getProperty ("bpmRange"));
        cookieBrowser = juce::jlimit (0, 4, (int) o->getProperty ("cookieBrowser"));
        if (o->hasProperty ("videoWatermark")) videoWatermark = (bool) o->getProperty ("videoWatermark");
        if (o->hasProperty ("videoRes")) videoRes = juce::jlimit (0, 5, (int) o->getProperty ("videoRes"));
        producerName = o->getProperty ("producerName").toString();
        videoArtists = o->getProperty ("videoArtists").toString();
    }
    // v1.0 downloaded the tools without checking them; clear those once so they
    // get re-downloaded with sha-256 verification
    if (! (bool) settings.getProperty ("toolsVerifiedV11", false))
    {
       #if JUCE_WINDOWS // v1.0 only ever existed on windows
        bool removed = false;
        for (auto n : { "yt-dlp", "ffmpeg", "ffprobe", "deno" })
            removed = binDir().getChildFile (juce::String (n) + kExe).deleteFile() || removed;
        if (removed) log ("removed unverified v1.0 tools");
       #endif
        auto* o = settings.getDynamicObject();
        if (o == nullptr) { settings = juce::var (new juce::DynamicObject()); o = settings.getDynamicObject(); }
        o->setProperty ("toolsVerifiedV11", true);
        o->setProperty ("exportFormat", exportFormat);
        o->setProperty ("bpmRange", bpmRange);
        rootDir().getChildFile ("settings.json").replaceWithText (juce::JSON::toString (settings));
    }

    loadLibrary();
    if (! toolsReady())
        status = "one-time setup - hit build";
}

Engine::~Engine()
{
    alive->store (false);
    cancelFlag.store (true);
    stop();
    pool.removeAllJobs (true, 5000);
    stretchPool.removeAllJobs (true, 5000);
}

juce::File Engine::rootDir() const   { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("halosampler"); }
juce::File Engine::libDir() const    { return rootDir().getChildFile ("library"); }
juce::File Engine::exportDir() const { return rootDir().getChildFile ("exports"); }
juce::File Engine::binDir() const    { return rootDir().getChildFile ("bin"); }

void Engine::log (const juce::String& line)
{
    const juce::ScopedLock sl (logLock);
    rootDir().createDirectory();
    logFile().appendText (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S  ") + line + "\n", false, false, "\n");
}

void Engine::getBpmRange (double& lo, double& hi) const
{
    if (bpmRange == 1)      { lo = 60;  hi = 120; }
    else if (bpmRange == 2) { lo = 100; hi = 200; }
    else                    { lo = 80;  hi = 180; }
}

void Engine::setBpmRange (int r)
{
    bpmRange = juce::jlimit (0, 2, r);
    saveSettings();
    ++changeCounter;
    if (! hasSample()) return;

    // re-detect the tempo of the loaded track with the new range
    auto src = original;
    const double rate = fileRate;
    double lo, hi; getBpmRange (lo, hi);
    const auto id = currentId;
    setStatus ("re-checking bpm...", 0.5f);
    pool.addJob ([this, src, rate, lo, hi, id]
    {
        const int n = src->getNumSamples();
        std::vector<float> mono ((size_t) n);
        for (int i = 0; i < n; ++i) mono[(size_t) i] = 0.5f * (src->getSample (0, i) + src->getSample (1, i));
        auto t = detectTempo (mono.data(), n, rate, lo, hi);
        post ([this, t, id]
        {
            if (currentId != id) return;
            fileTempo = t;
            for (auto& e : library) if (e.id == id) e.bpm = t.valid ? t.bpm : 0.0;
            saveLibrary();
            setStatus ("bpm range changed - now " + (t.valid ? juce::String (juce::roundToInt (displayTempo())) : juce::String ("-")) + " bpm");
        });
    });
}

juce::String Engine::cookieBrowserSpec() const
{
    switch (cookieBrowser)
    {
        case 1: return "firefox";
       #if JUCE_WINDOWS
        case 2: return "firefox:" + juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("librewolf").getFullPathName();
       #elif JUCE_MAC
        case 2: return "firefox:" + juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Application Support/librewolf").getFullPathName();
       #else
        case 2: return "firefox:" + juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".librewolf").getFullPathName();
       #endif
        case 3: return "edge";
        case 4: return "brave";
        default: return {};
    }
}

juce::String Engine::formatLabel() const
{
    return exportFormat == wav24 ? "wav 24" : exportFormat == mp3 ? "mp3 320" : "wav 16";
}

void Engine::saveSettings()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("exportFormat", exportFormat);
    o->setProperty ("bpmRange", bpmRange);
    o->setProperty ("cookieBrowser", cookieBrowser);
    o->setProperty ("videoWatermark", videoWatermark);
    o->setProperty ("videoRes", videoRes);
    o->setProperty ("producerName", producerName);
    o->setProperty ("videoArtists", videoArtists);
    o->setProperty ("toolsVerifiedV11", true);
    rootDir().getChildFile ("settings.json").replaceWithText (juce::JSON::toString (juce::var (o)));
}

//==============================================================================
juce::File Engine::findTool (const juce::String& name) const
{
    auto local = binDir().getChildFile (name + kExe);
    if (local.existsAsFile()) return local;

    juce::StringArray dirs;
    dirs.addTokens (juce::SystemStats::getEnvironmentVariable ("PATH", {}), juce::String::charToString (kPathSep), "\"");
   #if ! JUCE_WINDOWS
    // apps opened from the dock / launcher don't get the shell's PATH
    dirs.addArray ({ "/opt/homebrew/bin", "/usr/local/bin", "/opt/local/bin", "/usr/bin" });
   #endif
    for (auto& d : dirs)
    {
        if (d.trim().isEmpty() || ! juce::File::isAbsolutePath (d.trim())) continue;
        auto f = juce::File (d.trim()).getChildFile (name + kExe);
        if (f.existsAsFile()) return f;
    }
    return {};
}

bool Engine::toolsReady() const
{
    return findTool ("yt-dlp").existsAsFile() && findTool ("ffmpeg").existsAsFile() && findTool ("deno").existsAsFile();
}

static std::unique_ptr<juce::InputStream> openUrl (const juce::String& url, int& status)
{
    return juce::URL (url).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                  .withConnectionTimeoutMs (20000)
                                                  .withNumRedirectsToFollow (10)
                                                  .withStatusCode (&status));
}

bool Engine::fetchText (const juce::String& url, juce::String& out, juce::String& err)
{
    int status = 0;
    auto s = openUrl (url, status);
    if (s == nullptr || (status != 0 && status >= 400)) { err = "couldn't reach github (" + juce::String (status) + ")"; return false; }
    out = s->readEntireStreamAsString();
    return out.isNotEmpty();
}

bool Engine::downloadFile (const juce::String& url, const juce::File& dest, const juce::String& label, float p0, float p1, juce::String& err)
{
    auto tmp = dest.withFileExtension (dest.getFileExtension() + ".part");
    tmp.deleteFile();
    int status = 0;
    auto stream = openUrl (url, status);
    if (stream == nullptr || (status != 0 && status >= 400)) { err = "couldn't reach github (" + juce::String (status) + ")"; return false; }

    const auto total = stream->getTotalLength();
    {
        juce::FileOutputStream out (tmp);
        if (! out.openedOk()) { err = "can't write to " + tmp.getParentDirectory().getFullPathName(); return false; }
        juce::HeapBlock<char> buf (1 << 16);
        juce::int64 done = 0, lastPost = 0;
        for (;;)
        {
            if (! alive->load() || cancelFlag.load()) { err = "cancelled"; return false; }
            const int n = stream->read (buf, 1 << 16);
            if (n <= 0) break;
            out.write (buf, (size_t) n);
            done += n;
            if (done - lastPost > (1 << 20))
            {
                lastPost = done;
                const float frac = total > 0 ? (float) done / (float) total : 0.5f;
                postStatus ("setting up - downloading " + label + "  " + juce::String (done / (1024 * 1024)) + " mb", p0 + (p1 - p0) * frac);
            }
        }
        out.flush();
        if (done < 1024) { err = "download failed (" + juce::String (status) + ")"; return false; }
    }
    dest.deleteFile();
    return tmp.moveFileTo (dest);
}

bool Engine::verifySha256 (const juce::File& f, const juce::String& sumsUrl, const juce::String& pinned, const juce::String& assetName, juce::String& err)
{
    juce::String sums = pinned;
    if (pinned.isEmpty() && ! fetchText (sumsUrl, sums, err)) { err = "couldn't get checksum list - " + err; return false; }

    auto isHex64 = [] (const juce::String& t)
    {
        return t.length() == 64 && t.containsOnly ("0123456789abcdefABCDEF");
    };

    juce::String expected;
    // format 1: "<hash>  <file>" lines (yt-dlp, ffmpeg builds)
    for (auto& line : juce::StringArray::fromLines (sums))
    {
        auto toks = juce::StringArray::fromTokens (line.trim(), " \t", "");
        toks.removeEmptyStrings();
        if (toks.size() >= 2 && isHex64 (toks[0]) && toks[toks.size() - 1].trimCharactersAtStart ("*") == assetName)
        {
            expected = toks[0];
            break;
        }
    }
    // format 2: single file sum (deno, powershell style "Hash : ABC...")
    if (expected.isEmpty())
    {
        auto toks = juce::StringArray::fromTokens (sums, " \t\r\n:", "");
        for (auto& t : toks) if (isHex64 (t)) { expected = t; break; }
    }
    if (expected.isEmpty()) { err = "no checksum found for " + assetName; return false; }

    juce::FileInputStream in (f);
    if (! in.openedOk()) { err = "can't read " + f.getFileName(); return false; }
    const auto actual = juce::SHA256 (in).toHexString().removeCharacters (" ");
    log ("sha256 " + assetName + " expected " + expected.toLowerCase() + " got " + actual.toLowerCase());
    if (! actual.equalsIgnoreCase (expected))
    {
        err = assetName + " failed the checksum check - not using it";
        return false;
    }
    return true;
}

bool Engine::installTool (int which, float p0, float p1, juce::String& err)
{
    const auto& t = toolSpecs()[(size_t) which];
    binDir().createDirectory();
    auto dl = binDir().getChildFile (juce::String (t.assetName) + ".download");
    if (! downloadFile (t.url, dl, t.label, p0, p0 + (p1 - p0) * 0.9f, err)) { dl.deleteFile(); return false; }

    postStatus ("setting up - checking " + juce::String (t.label) + " checksum", p0 + (p1 - p0) * 0.92f);
    if (! verifySha256 (dl, t.sumsUrl != nullptr ? t.sumsUrl : "", t.pinnedSha != nullptr ? t.pinnedSha : "", t.assetName, err))
    {
        dl.deleteFile();
        return false;
    }

    postStatus ("setting up - unpacking " + juce::String (t.label), p0 + (p1 - p0) * 0.96f);
    auto writeTo = [] (juce::InputStream& in, const juce::File& target)
    {
        target.deleteFile();
        {
            juce::FileOutputStream out (target);
            if (! out.openedOk() || out.writeFromInputStream (in, -1) <= 0) return false;
        }
        return target.setExecutePermission (true);
    };

    bool ok = false;
    if (t.pack == Pack::raw)
    {
        auto target = binDir().getChildFile (juce::String (t.label) + kExe);
        target.deleteFile();
        ok = dl.moveFileTo (target) && target.setExecutePermission (true);
    }
    else if (t.pack == Pack::gz)
    {
        juce::FileInputStream raw (dl);
        juce::GZIPDecompressorInputStream gz (&raw, false, juce::GZIPDecompressorInputStream::gzipFormat);
        ok = raw.openedOk() && writeTo (gz, binDir().getChildFile (juce::String (t.label) + kExe));
    }
    else
    {
        int extracted = 0;
        juce::ZipFile z (dl);
        for (int i = 0; i < z.getNumEntries(); ++i)
        {
            auto name = z.getEntry (i)->filename.replaceCharacter ('\\', '/');
            for (auto want : t.zipEntries)
            {
                const juce::String w (want);
                if (name == w || name.endsWithIgnoreCase (w.startsWith ("/") ? w : "/" + w))
                {
                    std::unique_ptr<juce::InputStream> in (z.createStreamForEntry (i));
                    if (in != nullptr && writeTo (*in, binDir().getChildFile (w.fromLastOccurrenceOf ("/", false, false)))) ++extracted;
                }
            }
        }
        ok = extracted == (int) t.zipEntries.size();
    }
    dl.deleteFile();
    if (! ok) err = "couldn't unpack " + juce::String (t.label);
    return ok;
}

bool Engine::ensureTools (juce::String& err)
{
    if (toolsReady()) return true;
    const auto& specs = toolSpecs();
    float total = 0, done = 0;
    for (auto& t : specs) total += t.weight;

    for (size_t i = 0; i < specs.size(); ++i)
    {
        const float p0 = done / total;
        done += specs[i].weight;
        if (findTool (specs[i].label).existsAsFile()) continue;
        log ("installing " + juce::String (specs[i].label));
        if (! installTool ((int) i, p0, done / total, err))
        {
            log ("install failed: " + err);
            return false;
        }
    }
    if (! toolsReady()) { err = "setup failed - see settings"; return false; }
    log ("tools ready");
    return true;
}

void Engine::downloadTools (bool fresh)
{
    if (busy.exchange (true)) return;
    cancelFlag.store (false);
    runJob ([this, fresh]
    {
        if (fresh)
            for (auto n : { "yt-dlp", "ffmpeg", "ffprobe", "deno" })
                binDir().getChildFile (juce::String (n) + kExe).deleteFile();
        juce::String err;
        if (ensureTools (err)) postStatus ("all set - paste a link");
        else postStatus (err, -1.0f, true);
    });
}

void Engine::updateYtDlp()
{
    if (busy.exchange (true)) return;
    cancelFlag.store (false);
    runJob ([this]
    {
        auto yt = findTool ("yt-dlp");
        if (! yt.existsAsFile()) { postStatus ("yt-dlp not installed yet", -1, true); return; }
        postStatus ("updating yt-dlp...", 0.5f);
        juce::String last;
        const int code = runProcess ({ yt.getFullPathName(), "-U" }, [&] (const juce::String& l) { if (l.isNotEmpty()) last = l; }, 120000);
        postStatus (code == 0 ? "yt-dlp: " + last.toLowerCase() : "update failed: " + last, -1, code != 0);
    });
}

int Engine::runProcess (const juce::StringArray& args, std::function<void (const juce::String&)> onLine, int timeoutMs)
{
    juce::ChildProcess cp;
    log ("run: " + args.joinIntoString (" "));
    if (! cp.start (args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
    {
        log ("  failed to start");
        return -1;
    }

    const auto startMs = juce::Time::getMillisecondCounter();
    juce::MemoryBlock pending;
    char buf[4096];
    auto emit = [&] (const juce::String& l)
    {
        if (l.isEmpty()) return;
        if (! (l.startsWith ("[download]") && l.contains ("%") && ! l.contains ("100%"))) log ("  " + l);
        onLine (l);
    };
    auto flushLines = [&] (bool all)
    {
        auto* data = static_cast<const char*> (pending.getData());
        size_t start = 0;
        for (size_t i = 0; i < pending.getSize(); ++i)
        {
            if (data[i] == '\n' || data[i] == '\r')
            {
                emit (juce::String::fromUTF8 (data + start, (int) (i - start)).trim());
                start = i + 1;
            }
        }
        if (all && start < pending.getSize())
        {
            emit (juce::String::fromUTF8 (data + start, (int) (pending.getSize() - start)).trim());
            start = pending.getSize();
        }
        juce::MemoryBlock rest (data + start, pending.getSize() - start);
        pending = rest;
    };

    for (;;)
    {
        if (! alive->load() || cancelFlag.load() || juce::Time::getMillisecondCounter() - startMs > (juce::uint32) timeoutMs)
        {
            cp.kill();
            log ("  killed (cancel/timeout)");
            return -2;
        }
        // posix reads block until the whole chunk is full, so small chunks keep progress live
       #if JUCE_WINDOWS
        const int chunk = (int) sizeof (buf);
       #else
        const int chunk = 128;
       #endif
        const int n = cp.readProcessOutput (buf, chunk);
        if (n <= 0)
        {
            if (! cp.isRunning()) break;
            juce::Thread::sleep (20);
            continue;
        }
        pending.append (buf, (size_t) n);
        flushLines (false);
    }
    flushLines (true);
    // the loop only ends once the process has. don't poll it again here: juce's posix
    // version forgets the exit code (reports 0) if it's asked after the process is reaped
    const int code = (int) cp.getExitCode();
    log ("  exit code " + juce::String (code));
    return code;
}

//==============================================================================
void Engine::loadLibrary()
{
    library.clear();
    auto v = juce::JSON::parse (rootDir().getChildFile ("library.json"));
    if (auto* arr = v.getArray())
    {
        for (auto& item : *arr)
        {
            LibraryEntry e;
            e.id = item["id"].toString();
            e.title = item["title"].toString();
            e.url = item["url"].toString();
            e.file = item["file"].toString();
            e.duration = (double) item["duration"];
            e.bpm = (double) item["bpm"];
            e.keyPc = item.hasProperty ("keyPc") ? (int) item["keyPc"] : -1;
            e.keyMinor = (bool) item["keyMinor"];
            e.added = (juce::int64) item["added"];
            if (e.id.isNotEmpty()) library.add (e);
        }
    }
}

void Engine::saveLibrary()
{
    juce::Array<juce::var> arr;
    for (auto& e : library)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("id", e.id);
        o->setProperty ("title", e.title);
        o->setProperty ("url", e.url);
        o->setProperty ("file", e.file);
        o->setProperty ("duration", e.duration);
        o->setProperty ("bpm", e.bpm);
        o->setProperty ("keyPc", e.keyPc);
        o->setProperty ("keyMinor", e.keyMinor);
        o->setProperty ("added", e.added);
        arr.add (juce::var (o));
    }
    rootDir().getChildFile ("library.json").replaceWithText (juce::JSON::toString (juce::var (arr)));
}

void Engine::removeFromLibrary (const juce::String& id)
{
    for (int i = library.size(); --i >= 0;)
    {
        if (library[i].id == id)
        {
            juce::File f (library[i].file);
            if (f.isAChildOf (libDir())) f.deleteFile();
            library.remove (i);
        }
    }
    saveLibrary();
    ++changeCounter;
}

juce::String Engine::videoIdFromUrl (const juce::String& urlIn)
{
    auto url = urlIn.trim();
    juce::String id;
    if (url.contains ("youtu.be/"))           id = url.fromFirstOccurrenceOf ("youtu.be/", false, true);
    else if (url.contains ("v="))             id = url.fromFirstOccurrenceOf ("v=", false, true);
    else if (url.contains ("/shorts/"))       id = url.fromFirstOccurrenceOf ("/shorts/", false, true);
    else if (url.contains ("/live/"))         id = url.fromFirstOccurrenceOf ("/live/", false, true);
    else if (url.contains ("/embed/"))        id = url.fromFirstOccurrenceOf ("/embed/", false, true);
    else return {};
    id = id.initialSectionContainingOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-");
    return id.length() == 11 ? id : juce::String();
}

//==============================================================================
void Engine::post (std::function<void()> fn)
{
    auto token = alive;
    juce::MessageManager::callAsync ([token, fn] { if (token->load()) fn(); });
}

void Engine::setStatus (const juce::String& s, float prog, bool err)
{
    status = s; progress = prog; statusIsError = err; ++changeCounter;
    if (err) log ("error shown: " + s);
}

void Engine::postStatus (const juce::String& s, float prog, bool err)
{
    post ([this, s, prog, err] { setStatus (s, prog, err); });
}

void Engine::runJob (std::function<void()> fn)
{
    pool.addJob ([this, fn]
    {
        fn();
        busy.store (false);
        post ([this] { ++changeCounter; });
    });
}

bool Engine::decodeAndAnalyse (const juce::File& f, Decoded& out, juce::String& err)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (f));
    if (reader == nullptr) { err = "can't read " + f.getFileName(); return false; }
    const auto maxLen = (juce::int64) (reader->sampleRate * 60.0 * 15.0);
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    if (len <= 0) { err = "file is empty"; return false; }

    auto buf = std::make_shared<juce::AudioBuffer<float>> (2, len);
    reader->read (buf.get(), 0, len, 0, true, true);
    if (reader->numChannels == 1) buf->copyFrom (1, 0, *buf, 0, 0, len);

    std::vector<float> mono ((size_t) len);
    for (int i = 0; i < len; ++i) mono[(size_t) i] = 0.5f * (buf->getSample (0, i) + buf->getSample (1, i));

    double lo, hi; getBpmRange (lo, hi);
    out.buffer = buf;
    out.rate = reader->sampleRate;
    out.tempo = detectTempo (mono.data(), len, reader->sampleRate, lo, hi);
    out.key = detectKey (mono.data(), len, reader->sampleRate);
    return true;
}

void Engine::fetchUrl (const juce::String& urlIn)
{
    const auto url = urlIn.trim();
    if (url.isEmpty()) { setStatus ("paste a link first", -1, true); return; }
    if (! url.startsWithIgnoreCase ("http")) { setStatus ("that doesn't look like a link", -1, true); return; }
    if (busy.exchange (true)) return;
    cancelFlag.store (false);
    setStatus ("starting...", 0.02f);
    log ("fetch " + url);

    auto lib = library;
    runJob ([this, url, lib]
    {
        const auto id = videoIdFromUrl (url);
        if (id.isNotEmpty())
        {
            for (auto& e : lib)
            {
                if (e.id == id && juce::File (e.file).existsAsFile())
                {
                    Decoded d; juce::String err;
                    postStatus ("already in your library - loading from disk", 0.6f);
                    if (decodeAndAnalyse (juce::File (e.file), d, err))
                    {
                        auto entry = e;
                        post ([this, d, entry] { finishLoad (d, entry); setStatus ("already in your library - loaded from disk"); });
                    }
                    else postStatus (err, -1, true);
                    return;
                }
            }
        }

        juce::String err;
        if (! toolsReady()) { postStatus ("hit build first - it's a one-time setup", -1, true); return; }

        auto yt = findTool ("yt-dlp"), ff = findTool ("ffmpeg"), deno = findTool ("deno");
        auto info = libDir().getChildFile ("_last.txt");
        info.deleteFile();

        // plain watch?v= link: drops "&list=RD..." mix/radio junk that can confuse youtube
        auto fetchLink = url;
        if (id.isNotEmpty()) fetchLink = "https://www.youtube.com/watch?v=" + id;

        // attempt 1: normal. attempt 2: other youtube clients. attempt 3: your browser login (only if turned on)
        // youtube's bot wall depends on how the request looks, so try a few different ways
        // before giving up. IPv6 addresses (common on jio / airtel) get flagged a lot, so IPv4 goes first.
        juce::Array<juce::StringArray> attempts;
        if (id.isNotEmpty())
        {
            attempts.add ({ "-4", "--rm-cache-dir" });
            attempts.add ({ "-4", "--extractor-args", "youtube:player_client=tv,web_safari" });
            attempts.add ({ "-4", "--extractor-args", "youtube:player_client=mweb" });
            attempts.add ({ "--extractor-args", "youtube:player_client=web_embedded,tv" });
            attempts.add ({});
        }
        else attempts.add ({});
        const auto cookieSpec = cookieBrowserSpec();
        if (cookieSpec.isNotEmpty()) attempts.add ({ "--cookies-from-browser", cookieSpec });

        int code = -1;
        juce::StringArray lines;
        juce::String lastError;
        for (int attempt = 0; attempt < attempts.size(); ++attempt)
        {
            postStatus (attempt == 0 ? juce::String ("fetching info...") : "youtube pushed back - trying another way (" + juce::String (attempt + 1) + "/" + juce::String (attempts.size()) + ")...", 0.03f);
            log ("attempt " + juce::String (attempt + 1));
            info.deleteFile();
            juce::StringArray args { yt.getFullPathName(),
                                     "--no-playlist", "--newline", "--no-mtime", "--no-part", "--no-colors",
                                     "--js-runtimes", "deno:" + deno.getFullPathName(),
                                     "-f", "bestaudio/best", "-x", "--audio-format", "wav",
                                     "--ffmpeg-location", ff.getParentDirectory().getFullPathName(),
                                     "-o", libDir().getFullPathName() + juce::File::getSeparatorString() + "%(id)s.%(ext)s",
                                     "--playlist-items", "1",
                                     // json, no whitespace in the template: windows splits unquoted args on tabs/spaces
                                     "--print-to-file", "after_move:%(.{id,title,duration,filepath})j", info.getFullPathName() };
            args.addArray (attempts.getReference (attempt));
            args.add (fetchLink);

            lastError = {};
            code = runProcess (args, [&] (const juce::String& line)
            {
                if (line.startsWith ("ERROR")) lastError = line.fromFirstOccurrenceOf ("ERROR:", false, false).trim();
                if (line.startsWith ("[download]") && line.contains ("%"))
                {
                    auto pct = line.upToFirstOccurrenceOf ("%", false, false).fromLastOccurrenceOf (" ", false, false).getFloatValue();
                    postStatus ("downloading " + juce::String ((int) pct) + "%", 0.05f + 0.75f * pct / 100.0f);
                }
                else if (line.startsWith ("[ExtractAudio]"))
                    postStatus ("converting to wav...", 0.85f);
            }, 15 * 60 * 1000);

            if (code == -2 && cancelFlag.load()) { postStatus ("cancelled"); return; }
            lines = juce::StringArray::fromLines (info.loadFileAsString().trim());
            if (code == 0 && ! lines.isEmpty()) break;

            // these won't get better by retrying
            if (lastError.containsIgnoreCase ("Unsupported URL") || lastError.containsIgnoreCase ("Private video")
                || lastError.containsIgnoreCase ("Video unavailable") || lastError.containsIgnoreCase ("not a valid URL"))
                break;
        }

        if (code != 0 || lines.isEmpty())
        {
            // show youtube's / yt-dlp's real error, shortened - no guessing
            auto msg = lastError;
            if (msg.startsWithChar ('[')) msg = msg.fromFirstOccurrenceOf ("]", false, false).trim(); // drop "[youtube]"
            const auto idPrefix = msg.upToFirstOccurrenceOf (": ", false, false);
            if (idPrefix != msg && ! idPrefix.containsChar (' ')) msg = msg.substring (idPrefix.length() + 2).trim(); // and the video id
            msg = msg.upToFirstOccurrenceOf ("; please report", false, false);
            msg = msg.upToFirstOccurrenceOf (". Use --", false, false).upToFirstOccurrenceOf (" Use --", false, false);
            if (msg.isEmpty()) msg = "download failed (code " + juce::String (code) + ")";
            juce::String hint;
            if (lastError.containsIgnoreCase ("confirm you") && cookieSpec.isEmpty())
                hint = "  (tried " + juce::String (attempts.size()) + " ways)";
            postStatus (msg.toLowerCase().substring (0, 90) + hint, -1, true);
            return;
        }
        auto j = juce::JSON::parse (lines[lines.size() - 1]);
        LibraryEntry e;
        e.id = j["id"].toString();
        e.title = j["title"].toString();
        e.duration = (double) j["duration"];
        e.url = url;
        e.added = juce::Time::currentTimeMillis();
        juce::File file (j["filepath"].toString());
        if (! file.existsAsFile()) file = libDir().getChildFile (e.id + ".wav");
        e.file = file.getFullPathName();
        info.deleteFile();

        postStatus ("analysing bpm + key...", 0.93f);
        Decoded d;
        if (! decodeAndAnalyse (file, d, err)) { postStatus (err, -1, true); return; }
        post ([this, d, e] { finishLoad (d, e); setStatus ("downloaded - drag it in"); });
    });
}

void Engine::loadEntry (const LibraryEntry& entry)
{
    if (! juce::File (entry.file).existsAsFile())
    {
        if (entry.url.isNotEmpty()) { removeFromLibrary (entry.id); fetchUrl (entry.url); }
        else setStatus ("file is gone: " + juce::File (entry.file).getFileName(), -1, true);
        return;
    }
    if (busy.exchange (true)) return;
    cancelFlag.store (false);
    setStatus ("loading...", 0.5f);
    runJob ([this, entry]
    {
        Decoded d; juce::String err;
        if (decodeAndAnalyse (juce::File (entry.file), d, err))
            post ([this, d, entry] { finishLoad (d, entry); setStatus ("loaded from library"); });
        else postStatus (err, -1, true);
    });
}

void Engine::loadLocalFile (const juce::File& f)
{
    if (busy.exchange (true)) return;
    cancelFlag.store (false);
    setStatus ("analysing " + f.getFileName() + "...", 0.5f);
    runJob ([this, f]
    {
        Decoded d; juce::String err;
        if (! decodeAndAnalyse (f, d, err)) { postStatus (err, -1, true); return; }
        LibraryEntry e;
        e.id = "file-" + juce::String::toHexString (f.getFullPathName().hashCode64());
        e.title = f.getFileNameWithoutExtension();
        e.file = f.getFullPathName();
        e.duration = d.buffer->getNumSamples() / d.rate;
        e.added = juce::Time::currentTimeMillis();
        post ([this, d, e, f] { finishLoad (d, e); setStatus ("loaded " + f.getFileName()); });
    });
}

void Engine::finishLoad (Decoded d, LibraryEntry e)
{
    stop();
    original = d.buffer;
    fileRate = d.rate;
    fileTempo = d.tempo;
    fileKey = d.key;
    title = e.title;
    currentId = e.id;
    currentUrl = e.url;
    undoStack.clear();
    params = {};
    params.trimEnd = original->getNumSamples();
    selStart = selEnd = 0;
    exportedVersion = -1;
    stretched = nullptr;
    ++stretchGen;
    stretching = false;

    e.bpm = d.tempo.valid ? d.tempo.bpm : 0.0;
    e.keyPc = d.key.pitchClass;
    e.keyMinor = d.key.minor;
    e.duration = original->getNumSamples() / fileRate;
    for (int i = library.size(); --i >= 0;)
        if (library[i].id == e.id) library.remove (i);
    library.insert (0, e);
    saveLibrary();
    log ("loaded " + e.title + "  bpm " + juce::String (e.bpm, 2) + "  key " + d.key.shortName());
    render();
}

void Engine::requestLiveAnalysis (std::vector<float> mono, double sr)
{
    if (liveBusy.exchange (true)) return;
    pool.addJob ([this, mono = std::move (mono), sr]
    {
        float peak = 0;
        for (auto s : mono) peak = juce::jmax (peak, std::abs (s));
        TempoResult t; KeyResult k;
        const bool signal = peak > 0.01f;
        if (signal)
        {
            double lo, hi; getBpmRange (lo, hi);
            t = detectTempo (mono.data(), (int) mono.size(), sr, lo, hi);
            k = detectKey (mono.data(), (int) mono.size(), sr);
        }
        post ([this, t, k, signal]
        {
            liveHasSignal = signal;
            if (signal) { liveTempo = t; liveKey = k; }
            ++changeCounter;
        });
        liveBusy.store (false);
    });
}

//==============================================================================
void Engine::setParams (const EditParams& p, bool pushUndo)
{
    if (! hasSample() || p == params) return;
    if (pushUndo) undoStack.add (params);
    while (undoStack.size() > 100) undoStack.remove (0);
    params = p;
    render();
}

void Engine::undo()
{
    if (undoStack.isEmpty()) return;
    params = undoStack.getLast();
    undoStack.removeLast();
    selStart = selEnd = 0;
    render();
}

void Engine::setSelection (float a, float b)
{
    selStart = juce::jlimit (0.0f, 1.0f, juce::jmin (a, b));
    selEnd = juce::jlimit (0.0f, 1.0f, juce::jmax (a, b));
    renderStageB();
}

void Engine::trimToSelection()
{
    if (! hasSample() || ! hasSelection()) return;
    float a = selStart, b = selEnd;
    if (params.reverse) { const float na = 1.0f - b, nb = 1.0f - a; a = na; b = nb; }
    const auto len = (double) (params.trimEnd - params.trimStart);
    auto p = params;
    p.trimStart = params.trimStart + (juce::int64) (a * len);
    p.trimEnd = params.trimStart + (juce::int64) (b * len);
    if (p.trimEnd - p.trimStart < 64) return;
    selStart = selEnd = 0;
    setParams (p, true);
}

double Engine::displayTempo() const
{
    return fileTempo.valid ? fileTempo.bpm * params.speed : 0.0;
}

KeyResult Engine::displayKey() const { return fileKey.transposed (params.pitchSt); }

double Engine::fullLengthSeconds() const
{
    return full != nullptr ? full->getNumSamples() / fileRate : 0.0;
}

// stage A: trim + time-stretch / pitch-shift (expensive -> background, cached)
void Engine::render()
{
    if (! hasSample()) return;
    if (stretched != nullptr && params.sameStretch (stretchedFor)) { renderStageB(); return; }

    const auto p = params;
    auto src = original;
    const int s0 = (int) juce::jlimit<juce::int64> (0, src->getNumSamples(), p.trimStart);
    const int s1 = (int) juce::jlimit<juce::int64> (s0, src->getNumSamples(), p.trimEnd);
    const int baseLen = juce::jmax (1, s1 - s0);

    const bool needsStretch = ! juce::approximatelyEqual (p.speed, 1.0f) || p.pitchSt != 0;
    if (! needsStretch)
    {
        auto b = std::make_shared<juce::AudioBuffer<float>> (2, baseLen);
        for (int ch = 0; ch < 2; ++ch) b->copyFrom (ch, 0, *src, ch, s0, baseLen);
        stretched = b;
        stretchedFor = p;
        stretching = false;
        ++stretchGen;
        renderStageB();
        return;
    }

    const int gen = ++stretchGen;
    stretching = true;
    ++changeCounter;
    const double rate = fileRate;
    stretchPool.removeAllJobs (false, 0);
    stretchPool.addJob ([this, src, s0, baseLen, p, gen, rate]
    {
        const int outLen = juce::jmax (1, (int) std::round (baseLen / (double) p.speed));
        auto out = std::make_shared<juce::AudioBuffer<float>> (2, outLen);
        const float* in[2] = { src->getReadPointer (0) + s0, src->getReadPointer (1) + s0 };
        float* o[2] = { out->getWritePointer (0), out->getWritePointer (1) };

        signalsmith::stretch::SignalsmithStretch<float> st;
        st.presetDefault (2, (float) rate);
        st.setTransposeSemitones ((float) p.pitchSt);
        if (! st.exact (in, baseLen, o, outLen))
        {
            // too short to stretch properly: plain copy/resample fallback
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < outLen; ++i)
                    o[ch][i] = in[ch][juce::jmin (baseLen - 1, (int) (i * (double) p.speed))];
        }
        post ([this, out, p, gen]
        {
            if (gen != stretchGen) return; // a newer setting won
            stretched = out;
            stretchedFor = p;
            stretching = false;
            renderStageB();
        });
    });
}

// stage B: cheap stuff on top of the stretched audio
void Engine::renderStageB()
{
    if (stretched == nullptr) return;
    const int len = stretched->getNumSamples();
    auto f = std::make_shared<juce::AudioBuffer<float>> (*stretched);
    if (params.reverse) f->reverse (0, len);
    if (params.normalize)
    {
        const float peak = f->getMagnitude (0, len);
        if (peak > 1e-6f) f->applyGain (0.966f / peak);
    }
    if (! juce::approximatelyEqual (params.volDb, 0.0f)) f->applyGain (juce::Decibels::decibelsToGain (params.volDb));
    full = f;

    int a = 0, b = len;
    if (hasSelection()) { a = (int) (selStart * len); b = juce::jmax (a + 1, (int) (selEnd * len)); }
    auto o = std::make_shared<juce::AudioBuffer<float>> (2, b - a);
    for (int ch = 0; ch < 2; ++ch) o->copyFrom (ch, 0, *f, ch, a, b - a);
    const int fadeLen = juce::jmin ((b - a) / 4, (int) (fileRate * 0.5));
    if (fadeLen > 1)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            float* d = o->getWritePointer (ch);
            for (int i = 0; i < fadeLen; ++i)
            {
                const float g = std::sin (juce::MathConstants<float>::halfPi * (float) i / (float) fadeLen);
                if (params.fadeIn)  d[i] *= g;
                if (params.fadeOut) d[(b - a) - 1 - i] *= g;
            }
        }
    }
    output = o;

    SharedBuffer old;
    {
        const juce::SpinLock::ScopedLockType sl (previewLock);
        old = previewBuffer;
        previewBuffer = output;
        previewRate = fileRate;
        if (playPos.load() >= output->getNumSamples()) playPos.store (0.0);
    }
    old.reset();
    ++renderVersion;
    ++changeCounter;
}

void Engine::togglePlay()
{
    if (! hasSample()) return;
    if (playing.load()) { stop(); return; }
    playPos.store (0.0);
    playing.store (true);
    ++changeCounter;
}

void Engine::stop()
{
    playing.store (false);
    playPos.store (0.0);
    ++changeCounter;
}

//==============================================================================
void Engine::makeVideo (const juce::File& frame, const juce::File& audio, const juce::File& out, double seconds,
                        std::function<void (juce::File)> onDone)
{
    auto ff = findTool ("ffmpeg");
    if (! ff.existsAsFile()) { setStatus ("making videos needs ffmpeg - hit build first", -1, true); onDone ({}); return; }
    if (busy.exchange (true)) { setStatus ("busy - wait a sec", -1, true); onDone ({}); return; }
    cancelFlag.store (false);
    setStatus ("making video...", 0.01f);
    log ("make video " + out.getFullPathName());

    runJob ([this, ff, frame, audio, out, seconds, onDone]
    {
        out.getParentDirectory().createDirectory();
        out.deleteFile();
        // still image looped over the audio. 2 fps + stillimage tuning keeps it tiny and quick;
        // youtube is fine with that for a static picture.
        juce::StringArray args { ff.getFullPathName(), "-y", "-hide_banner", "-loglevel", "error",
                                 "-progress", "pipe:1", "-nostats",
                                 "-loop", "1", "-framerate", "2", "-i", frame.getFullPathName(),
                                 "-i", audio.getFullPathName(),
                                 "-map", "0:v:0", "-map", "1:a:0",
                                 "-c:v", "libx264", "-preset", "veryfast", "-tune", "stillimage", "-crf", "18",
                                 "-pix_fmt", "yuv420p", "-r", "2",
                                 "-c:a", "aac", "-b:a", "320k", "-ar", "48000",
                                 "-shortest", "-movflags", "+faststart",
                                 out.getFullPathName() };
        const int code = runProcess (args, [&] (const juce::String& line)
        {
            if (line.startsWith ("out_time_ms=") && seconds > 0)
            {
                const double t = line.fromFirstOccurrenceOf ("=", false, false).getLargeIntValue() / 1.0e6;
                postStatus ("making video " + juce::String (juce::jlimit (0, 100, (int) (100.0 * t / seconds))) + "%",
                            (float) juce::jlimit (0.0, 1.0, t / seconds));
            }
        }, 30 * 60 * 1000);
        frame.deleteFile();
        const bool ok = code == 0 && out.existsAsFile() && out.getSize() > 1024;
        post ([this, ok, out, onDone]
        {
            if (ok) { lastVideo = out; setStatus ("video ready - " + out.getFileName()); }
            else setStatus (cancelFlag.load() ? "cancelled" : "video failed - see settings > log", -1, ! cancelFlag.load());
            onDone (ok ? out : juce::File());
        });
    });
}

//==============================================================================
static juce::String safeName (juce::String s)
{
    s = s.removeCharacters ("\\/:*?\"<>|").replaceCharacters ("\t\r\n", "   ").trim();
    while (s.contains ("  ")) s = s.replace ("  ", " ");
    if (s.length() > 70) s = s.substring (0, 70).trim();
    return s.isEmpty() ? juce::String ("sample") : s;
}

juce::File Engine::exportCurrent (juce::String& error)
{
    if (output == nullptr) { error = "nothing loaded"; return {}; }
    if (stretching) { error = "still processing - one sec"; return {}; }
    if (exportedVersion == renderVersion && exportedFormat == exportFormat && exportedFile.existsAsFile())
        return exportedFile;

    juce::StringArray tags;
    if (! juce::approximatelyEqual (params.speed, 1.0f)) tags.add (juce::String (params.speed, 2) + "x");
    if (params.pitchSt != 0) tags.add ((params.pitchSt > 0 ? "+" : "") + juce::String (params.pitchSt) + "st");
    if (params.reverse) tags.add ("rev");
    if (params.trimStart > 0 || params.trimEnd < original->getNumSamples() || hasSelection()) tags.add ("cut");
    const auto tempo = displayTempo();
    if (tempo > 0) tags.add (juce::String (juce::roundToInt (tempo)) + "bpm");
    const auto key = displayKey();
    if (key.valid()) tags.add (key.noteName().replace ("#", "s") + (key.minor ? "m" : ""));

    const juce::String ext = exportFormat == mp3 ? ".mp3" : ".wav";
    auto base = safeName (title) + (tags.isEmpty() ? juce::String() : " [" + tags.joinIntoString (" ") + "]");
    exportDir().createDirectory();
    auto file = exportDir().getChildFile (base + ext);
    for (int i = 2; file.exists(); ++i) file = exportDir().getChildFile (base + " " + juce::String (i) + ext);

    auto writeWav = [&] (const juce::File& target, int bits) -> bool
    {
        target.deleteFile();
        juce::WavAudioFormat wav;
        auto* stream = new juce::FileOutputStream (target);
        if (! stream->openedOk()) { delete stream; error = "can't write " + target.getFileName(); return false; }
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (stream, fileRate, 2, bits, {}, 0));
        if (w == nullptr) { delete stream; error = "wav writer failed"; return false; }
        return w->writeFromAudioSampleBuffer (*output, 0, output->getNumSamples());
    };

    if (exportFormat == mp3)
    {
        auto ff = findTool ("ffmpeg");
        if (! ff.existsAsFile()) { error = "mp3 needs ffmpeg - set up tools in settings"; return {}; }
        if (! busy.load()) cancelFlag.store (false);
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("halosampler_tmp.wav");
        if (! writeWav (tmp, 24)) return {};
        const int code = runProcess ({ ff.getFullPathName(), "-y", "-hide_banner", "-loglevel", "error", "-i", tmp.getFullPathName(),
                                       "-codec:a", "libmp3lame", "-b:a", "320k", file.getFullPathName() }, [] (const juce::String&) {}, 60000);
        tmp.deleteFile();
        if (code != 0 || ! file.existsAsFile()) { error = "mp3 encode failed"; return {}; }
    }
    else if (! writeWav (file, exportFormat == wav24 ? 24 : 16))
        return {};

    exportedVersion = renderVersion;
    exportedFormat = exportFormat;
    exportedFile = file;
    return file;
}
}
