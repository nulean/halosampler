#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

namespace halo
{
namespace col
{
    const juce::Colour bg       { 0xffe5e5e5 };
    const juce::Colour card     { 0xffeeeeee };
    const juce::Colour field    { 0xfff7f7f5 };
    const juce::Colour pill     { 0xffeaeaea };
    const juce::Colour pillOn   { 0xffd6d6d6 };
    const juce::Colour border   { 0xff8e8e8e };
    const juce::Colour softLine { 0xffc4c4c4 };
    const juce::Colour text     { 0xff1c1c1c };
    const juce::Colour dim      { 0xff555555 };
    const juce::Colour faint    { 0xff9a9a9a };
    const juce::Colour wave     { 0xff222222 };
    const juce::Colour waveBg   { 0xfff4f4f4 };
    const juce::Colour error    { 0xffb3261e };
}

juce::Font mono (float height, bool bold = false);
juce::String u8 (const char* s);

class HaloLAF : public juce::LookAndFeel_V4
{
public:
    HaloLAF();
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return mono (13.0f); }
    juce::Font getLabelFont (juce::Label&) override { return mono (12.5f); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return mono (12.5f); }
    juce::Font getPopupMenuFont() override { return mono (13.0f); }
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
};

// pill style button; "ghost" = no outline (footer tabs); icon: 1 = play, 2 = stop
class Pill : public juce::TextButton
{
public:
    Pill (const juce::String& t = {}, bool ghostStyle = false) : juce::TextButton (t) { getProperties().set ("ghost", ghostStyle); }
    void setIcon (int i) { getProperties().set ("icon", i); repaint(); }
};

// link box: clicking it while empty fills it from the clipboard
// (FL Studio grabs ctrl+v before plugins see it)
class LinkBox : public juce::TextEditor
{
public:
    void mouseDown (const juce::MouseEvent& e) override;
};

class WaveformView : public juce::Component
{
public:
    explicit WaveformView (Engine& e) : engine (e) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    std::function<void (const juce::String&, bool)> onMessage;
private:
    Engine& engine;
    std::vector<float> peaks; int peakVersion = -1, peakWidth = 0;
    float downX = 0; bool dragging = false, dragOut = false, dragOutStarted = false;
    bool insideSelection (float x) const;
    float toNorm (float x) const { return juce::jlimit (0.0f, 1.0f, x / (float) juce::jmax (1, getWidth())); }
};

class DragZone : public juce::Component
{
public:
    explicit DragZone (Engine& e) : engine (e) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    std::function<void (const juce::String&, bool)> onMessage;
    std::function<void()> onClick;
private:
    Engine& engine;
    bool started = false, wasDragged = false;
};

class NuleaLink : public juce::Component
{
public:
    NuleaLink() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
};

// shown in place of the main card until the tools are installed
class SetupPanel : public juce::Component
{
public:
    explicit SetupPanel (Engine& e);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
private:
    Engine& engine;
    Pill buildBtn { "build" }, folderBtn { "i'll add them myself" };
};

//==============================================================================
class Page : public juce::Component
{
public:
    Page (const juce::String& t, Engine& e) : title (t), engine (e)
    {
        close.setButtonText (u8 ("\xc3\x97")); // ×
        addAndMakeVisible (close);
    }
    void paintFrame (juce::Graphics& g);
    void resizedFrame() { close.setBounds (getWidth() - 44, 14, 28, 28); }
    juce::Rectangle<int> content() const { return getLocalBounds().reduced (20).withTrimmedTop (36).withTrimmedBottom (22); }
    juce::String title;
    Pill close;
protected:
    Engine& engine;
};

class HistoryPage : public Page, private juce::ListBoxModel
{
public:
    explicit HistoryPage (Engine& e);
    void paint (juce::Graphics& g) override { paintFrame (g); }
    void resized() override;
    void refresh() { list.updateContent(); list.repaint(); repaint(); }
    std::function<void()> onLoaded;
private:
    juce::ListBox list;
    int getNumRows() override { return engine.library.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
};

class BpmKeyPage : public Page
{
public:
    explicit BpmKeyPage (HaloProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    bool liveMode = false;
private:
    HaloProcessor& proc;
    Pill fileBtn { "file" }, liveBtn { "live" }, halfBtn { "/2" }, dblBtn { "x2" }, copyBtn { "copy" };
    double mult = 1.0;
    juce::Rectangle<int> tempoCard, keyCard, tuneCard;
};

class VideoPage : public Page
{
public:
    explicit VideoPage (Engine& e);
    ~VideoPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void setCover (const juce::File& f);
    void setAudio (const juce::File& f);
private:
    Pill useLoadedBtn { "loaded track" }, pickAudioBtn { "pick audio" }, pickCoverBtn { "pick cover" }, watermarkBtn { "watermark" };
    Pill copyTitle { "copy" }, copyDesc { "copy" }, copyTags { "copy" }, makeBtn { "make video" }, uploadBtn { "open youtube upload" };
    juce::TextEditor artists, beatName, producer, title, desc, tags;
    juce::ComboBox resBox;
    juce::Image cover;
    juce::File coverFile, audioFile;
    bool useLoaded = true, titleEdited = false, descEdited = false, tagsEdited = false, settingText = false;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::AudioFormatManager formats;
    juce::Rectangle<int> previewArea;
    juce::String lastLoadedId;
    int uploadStep = 0;
    juce::File lastVideoSeen;

    juce::String beatNameOrTitle() const;
    void regenerate();
    juce::Image renderFrame() const;
    void make();
    void setupEditor (juce::TextEditor& te, bool multiLine, const juce::String& placeholder);
};

class SettingsPage : public Page
{
public:
    explicit SettingsPage (Engine& e);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
private:
    Pill fmt[3] { Pill ("wav 16"), Pill ("wav 24"), Pill ("mp3 320") };
    Pill range[3] { Pill ("80-180"), Pill ("60-120"), Pill ("100-200") };
    Pill libBtn { "library" }, expBtn { "exports" }, binBtn { "tools folder" }, logBtn { "open log" };
    Pill toolsBtn { "set up tools" }, freshBtn { "re-download" }, updateBtn { "update yt-dlp" };
    Pill cookie[5] { Pill ("off"), Pill ("firefox"), Pill ("librewolf"), Pill ("edge"), Pill ("brave") };
    juce::Rectangle<int> toolsStatusArea;
};
}

//==============================================================================
class HaloEditor : public juce::AudioProcessorEditor,
                   public juce::FileDragAndDropTarget,
                   private juce::Timer
{
public:
    explicit HaloEditor (HaloProcessor&);
    ~HaloEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint(); }

private:
    HaloProcessor& proc;
    halo::Engine& engine;
    halo::HaloLAF laf;
    juce::Image angelsLeft, angelsRight;

    halo::LinkBox linkBox;
    halo::Pill goBtn, pasteBtn { "paste" };
    halo::Pill fmt[3] { halo::Pill ("wav 16"), halo::Pill ("wav 24"), halo::Pill ("mp3") };

    halo::Pill playBtn;
    halo::WaveformView wave { engine };
    halo::Pill loopBtn { "loop" }, trimBtn { "trim" }, revBtn { "reverse" }, fadeInBtn { "fade in" },
               fadeOutBtn { "fade out" }, normBtn { "normalize" }, undoBtn { "undo" };
    juce::Slider volSlider, speedSlider, pitchSlider;
    halo::Pill pitchBtn { "pitch" }, exportBtn { "export" }, folderBtn { "folder" };
    halo::DragZone dragZone { engine };
    halo::SetupPanel setupPanel { engine };
    halo::NuleaLink nuleaLink;
    juce::Rectangle<int> linkFrame;
    std::unique_ptr<juce::FileChooser> loadChooser;
    bool linkFocused = false;
    bool pitchOpen = false;

    halo::Pill tabHistory { "history", true }, tabBpm { "bpm/key", true }, tabVideo { "video", true }, tabSettings { "settings", true };
    halo::HistoryPage historyPage { engine };
    halo::BpmKeyPage bpmPage { proc };
    halo::SettingsPage settingsPage { engine };
    halo::VideoPage videoPage { engine };

    juce::Rectangle<int> headerArea, statusArea, cardArea, footerArea, emptyArea, hintArea;
    int lastCounter = -1, liveTick = 0;
    bool dropHover = false, wasPlaying = false;
    juce::String flash; bool flashIsError = false; juce::uint32 flashUntil = 0;

    void timerCallback() override;
    void refreshControls();
    void showPage (juce::Component* page);
    void toggleParam (std::function<void (halo::EditParams&)> fn);
    void setupSlider (juce::Slider& s, std::function<void (halo::EditParams&, double)> apply, bool commitOnRelease);
    void showFlash (const juce::String& m, bool err);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HaloEditor)
};
