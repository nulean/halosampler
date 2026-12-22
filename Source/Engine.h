#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>
#include "Analysis.h"
#include <atomic>
#include <memory>

namespace halo
{
struct EditParams
{
    juce::int64 trimStart = 0, trimEnd = 0; // in original samples
    bool reverse = false, fadeIn = false, fadeOut = false, normalize = false;
    float volDb = 0.0f;
    float speed = 1.0f;   // time-stretch, pitch preserved
    int pitchSt = 0;      // pitch shift, speed preserved

    bool sameStretch (const EditParams& o) const
    {
        return trimStart == o.trimStart && trimEnd == o.trimEnd
            && juce::approximatelyEqual (speed, o.speed) && pitchSt == o.pitchSt;
    }
    bool operator== (const EditParams& o) const
    {
        return sameStretch (o) && reverse == o.reverse && fadeIn == o.fadeIn && fadeOut == o.fadeOut
            && normalize == o.normalize && juce::approximatelyEqual (volDb, o.volDb);
    }
    bool operator!= (const EditParams& o) const { return ! (*this == o); }
};

struct LibraryEntry
{
    juce::String id, title, url, file;
    double duration = 0, bpm = 0;
    int keyPc = -1; bool keyMinor = false;
    juce::int64 added = 0;
};

using SharedBuffer = std::shared_ptr<const juce::AudioBuffer<float>>;

class Engine
{
public:
    Engine();
    ~Engine();

    //=== folders / settings ==================================================
    juce::File rootDir() const;
    juce::File libDir() const;
    juce::File exportDir() const;
    juce::File binDir() const;
    juce::File logFile() const { return rootDir().getChildFile ("log.txt"); }

    enum ExportFormat { wav16 = 0, wav24, mp3 };
    int exportFormat = wav16;
    int bpmRange = 0; // 0: 80-180, 1: 60-120, 2: 100-200
    int cookieBrowser = 0; // 0 off, 1 firefox, 2 librewolf, 3 edge, 4 brave (only used if youtube asks)
    // type beat video settings
    bool videoWatermark = true;
    int videoRes = 1; // index into videoSizes()
    static juce::StringArray videoSizeNames() { return { "1280 x 720  (720p)", "1920 x 1080  (1080p)", "2560 x 1440  (1440p)", "3840 x 2160  (4k)", "1080 x 1080  (square)", "1080 x 1920  (shorts)" }; }
    static juce::Point<int> videoSize (int i)
    {
        const juce::Point<int> s[] = { { 1280, 720 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 }, { 1080, 1080 }, { 1080, 1920 } };
        return s[juce::jlimit (0, 5, i)];
    }
    juce::String producerName, videoArtists;
    juce::File videoDir() const { return exportDir().getChildFile ("videos"); }
    // async: still frame + audio -> mp4 with ffmpeg. onDone gets the mp4 (or {} on failure)
    void makeVideo (const juce::File& frame, const juce::File& audio, const juce::File& out, double seconds,
                    std::function<void (juce::File)> onDone);
    juce::File lastVideo;
    juce::String cookieBrowserSpec() const;
    void setBpmRange (int r);
    void getBpmRange (double& lo, double& hi) const;
    juce::String formatLabel() const;
    void saveSettings();

    void log (const juce::String& line);

    //=== tools ===============================================================
    juce::File findTool (const juce::String& name) const;
    bool toolsReady() const;
    void downloadTools (bool fresh);  // async; fresh = delete + re-download (verified)
    void updateYtDlp();               // async

    //=== library =============================================================
    juce::Array<LibraryEntry> library;
    void loadLibrary();
    void saveLibrary();
    void removeFromLibrary (const juce::String& id);
    static juce::String videoIdFromUrl (const juce::String& url);

    //=== jobs ================================================================
    void fetchUrl (const juce::String& url);              // async
    void loadEntry (const LibraryEntry& e);               // async
    void loadLocalFile (const juce::File& f);             // async
    void requestLiveAnalysis (std::vector<float> mono, double sr); // async
    bool isBusy() const { return busy.load(); }
    void cancel() { cancelFlag.store (true); }

    //=== status (message thread) =============================================
    juce::String status = "paste a link to start";
    float progress = -1.0f;    // -1 = hidden
    bool statusIsError = false;
    int changeCounter = 0;     // bumped on any change the UI should repaint for

    //=== loaded sample (message thread) ======================================
    bool hasSample() const { return original != nullptr; }
    juce::String title, currentId, currentUrl;
    double fileRate = 44100.0;
    TempoResult fileTempo; KeyResult fileKey;
    TempoResult liveTempo; KeyResult liveKey;
    bool liveHasSignal = false;

    EditParams params;
    void setParams (const EditParams& p, bool pushUndo);
    void beginSliderGesture() { gestureStart = params; }
    void endSliderGesture() { if (gestureStart != params) { undoStack.add (gestureStart); ++changeCounter; } }
    void undo();
    bool canUndo() const { return ! undoStack.isEmpty(); }
    void trimToSelection();
    bool isStretching() const { return stretching; }

    // selection (normalized in rendered/full buffer). selEnd <= selStart => none
    float selStart = 0, selEnd = 0;
    bool hasSelection() const { return selEnd - selStart > 0.002f; }
    void setSelection (float a, float b);

    SharedBuffer full;     // processed whole (trim/stretch/reverse/normalize/vol)
    SharedBuffer output;   // selection + fades: what you hear & what you drag
    int renderVersion = 0;
    double displayTempo() const;  // tempo adjusted for speed
    KeyResult displayKey() const;
    double fullLengthSeconds() const;

    //=== export ==============================================================
    juce::File exportCurrent (juce::String& error);

    //=== preview (audio thread reads) ========================================
    juce::SpinLock previewLock;
    SharedBuffer previewBuffer;
    double previewRate = 44100.0;
    std::atomic<bool> playing { false }, looping { false };
    std::atomic<double> playPos { 0.0 }; // samples into previewBuffer
    void togglePlay();
    void stop();

private:
    std::shared_ptr<juce::AudioBuffer<float>> original;
    juce::Array<EditParams> undoStack;
    EditParams gestureStart;
    juce::ThreadPool pool { 2 }, stretchPool { 1 };
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    std::atomic<bool> busy { false }, liveBusy { false }, cancelFlag { false };
    juce::AudioFormatManager formats;
    juce::CriticalSection logLock;

    // stretch cache
    SharedBuffer stretched;
    EditParams stretchedFor;
    bool stretching = false;
    int stretchGen = 0;

    int exportedVersion = -1, exportedFormat = -1;
    juce::File exportedFile;

    void render();
    void renderStageB();
    void setStatus (const juce::String& s, float prog = -1.0f, bool err = false);
    void postStatus (const juce::String& s, float prog = -1.0f, bool err = false);
    void post (std::function<void()> fn);
    void runJob (std::function<void()> fn);

    // job helpers (background thread)
    struct Decoded { std::shared_ptr<juce::AudioBuffer<float>> buffer; double rate = 0; TempoResult tempo; KeyResult key; };
    bool decodeAndAnalyse (const juce::File& f, Decoded& out, juce::String& err);
    void finishLoad (Decoded d, LibraryEntry e);
    bool downloadFile (const juce::String& url, const juce::File& dest, const juce::String& label, float p0, float p1, juce::String& err);
    bool fetchText (const juce::String& url, juce::String& out, juce::String& err);
    bool verifySha256 (const juce::File& f, const juce::String& sumsUrl, const juce::String& pinned, const juce::String& assetName, juce::String& err);
    bool installTool (int which, float p0, float p1, juce::String& err);
    bool ensureTools (juce::String& err);
    int runProcess (const juce::StringArray& args, std::function<void (const juce::String&)> onLine, int timeoutMs);

    JUCE_DECLARE_NON_COPYABLE (Engine)
};
}
