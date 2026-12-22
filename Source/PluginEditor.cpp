#include "PluginEditor.h"
#include "BinaryData.h"

#if JUCE_WINDOWS
 #define SETUP_SIZE "about 200 mb"
#else
 #define SETUP_SIZE "about 130 mb"
#endif

namespace halo
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

juce::Font mono (float height, bool bold)
{
    static const juce::String name = []
    {
        auto all = juce::Font::findAllTypefaceNames();
        for (auto c : { "Consolas", "Cascadia Mono", "JetBrains Mono", "DejaVu Sans Mono", "Liberation Mono", "Menlo" })
            if (all.contains (c)) return juce::String (c);
        return juce::Font::getDefaultMonospacedFontName();
    }();
    return juce::Font (name, height, bold ? juce::Font::bold : juce::Font::plain);
}

static juce::String fmtTime (double secs, bool tenths = false)
{
    if (secs < 0) secs = 0;
    const int m = (int) (secs / 60.0);
    const double s = secs - m * 60;
    return tenths ? juce::String (m) + ":" + juce::String (s, 1).paddedLeft ('0', 4)
                  : juce::String (m) + ":" + juce::String ((int) s).paddedLeft ('0', 2);
}

static juce::String fmtBpm (double bpm, int decimals = 1)
{
    if (bpm <= 0) return "-";
    return decimals == 0 ? juce::String (juce::roundToInt (bpm)) : juce::String (bpm, decimals);
}

//==============================================================================
HaloLAF::HaloLAF()
{
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, col::text);
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::highlightColourId, juce::Colour (0xffcfd8e6));
    setColour (juce::TextEditor::highlightedTextColourId, col::text);
    setColour (juce::CaretComponent::caretColourId, col::text);
    setColour (juce::Label::textColourId, col::dim);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ScrollBar::thumbColourId, col::softLine);
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, juce::Colour (0xffcfd8e6));
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::PopupMenu::backgroundColourId, col::field);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::pillOn);
    setColour (juce::PopupMenu::highlightedTextColourId, col::text);
}

void HaloLAF::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.75f);
    const bool ghost = b.getProperties()["ghost"];
    const bool on = b.getToggleState();
    if (ghost)
    {
        if (on)
        {
            g.setColour (col::text);
            g.fillRoundedRectangle (r.getCentreX() - 16, r.getBottom() - 3, 32, 2, 1);
        }
        return;
    }
    const float rad = juce::jmin (9.0f, r.getHeight() * 0.42f);
    g.setColour (juce::Colours::black.withAlpha (0.06f));
    g.fillRoundedRectangle (r.translated (0, 1.2f), rad);
    auto fill = on ? col::pillOn : col::pill;
    if (down) fill = fill.darker (0.06f);
    else if (over) fill = fill.brighter (0.25f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, rad);
    g.setColour (b.isEnabled() ? (on ? col::dim : col::border) : col::softLine);
    g.drawRoundedRectangle (r, rad, on ? 1.4f : 1.1f);
}

void HaloLAF::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    const bool ghost = b.getProperties()["ghost"];
    const int icon = b.getProperties()["icon"];
    auto bounds = b.getLocalBounds().toFloat();
    if (icon != 0)
    {
        g.setColour (col::text);
        const auto c = bounds.getCentre();
        if (icon == 1)
        {
            juce::Path p;
            p.addTriangle (c.x - 4.0f, c.y - 6.0f, c.x - 4.0f, c.y + 6.0f, c.x + 6.0f, c.y);
            g.fillPath (p);
        }
        else g.fillRoundedRectangle (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f, 1.5f);
        return;
    }
    auto c = ghost ? (b.getToggleState() || over ? col::text : col::text.withAlpha (0.8f))
                   : (b.isEnabled() ? col::text : col::faint);
    g.setColour (c);
    g.setFont (mono (ghost ? 12.5f : 13.0f, ghost && b.getToggleState()));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1);
}

void HaloLAF::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cy = y + h * 0.5f;
    g.setColour (col::softLine);
    g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);

    // tick at the neutral value (0 db / 1.00x / 0 st)
    const double neutral = s.getProperties().getWithDefault ("neutral", 0.0);
    if (neutral >= s.getMinimum() && neutral <= s.getMaximum())
    {
        const float nx = (float) s.getPositionOfValue (neutral);
        g.setColour (col::faint);
        g.fillRect (nx - 0.5f, cy - 5.0f, 1.0f, 10.0f);
    }

    g.setColour (juce::Colours::black.withAlpha (0.10f));
    g.fillEllipse (pos - 9.0f, cy - 8.0f, 18.0f, 18.0f);
    g.setColour (juce::Colours::white);
    g.fillEllipse (pos - 8.0f, cy - 8.0f, 16.0f, 16.0f);
    g.setColour (col::dim);
    g.drawEllipse (pos - 7.0f, cy - 7.0f, 14.0f, 14.0f, 2.6f);
}

void HaloLAF::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.75f);
    g.setColour (col::pill);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (box.isMouseOver (true) ? col::dim : col::border);
    g.drawRoundedRectangle (r, 8.0f, 1.1f);
    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = h * 0.5f;
    arrow.addTriangle (ax - 4.5f, ay - 2.0f, ax + 4.5f, ay - 2.0f, ax, ay + 3.5f);
    g.setColour (col::text);
    g.fillPath (arrow);
}

juce::Label* HaloLAF::createSliderTextBox (juce::Slider&)
{
    auto* l = new juce::Label();
    l->setJustificationType (juce::Justification::centredLeft);
    l->setFont (mono (13.0f));
    l->setColour (juce::Label::textColourId, col::text);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setInterceptsMouseClicks (false, false);
    return l;
}

void HaloLAF::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    if (te.getProperties()["bare"]) return;
    g.setColour (col::field);
    g.fillRoundedRectangle (0.75f, 0.75f, w - 1.5f, h - 1.5f, 10.0f);
}

void HaloLAF::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    if (te.getProperties()["bare"]) return;
    g.setColour (te.hasKeyboardFocus (true) ? col::text : col::border);
    g.drawRoundedRectangle (0.75f, 0.75f, w - 1.5f, h - 1.5f, 10.0f, 1.2f);
}

//==============================================================================
void LinkBox::mouseDown (const juce::MouseEvent& e)
{
    juce::TextEditor::mouseDown (e);
    if (getText().trim().isEmpty())
    {
        auto clip = juce::SystemClipboard::getTextFromClipboard().trim();
        if (clip.startsWithIgnoreCase ("http") && ! clip.containsAnyOf (" \n\r\t"))
        {
            setText (clip, false);
            selectAll();
        }
    }
}

//==============================================================================
// "fl studio", "ableton live 12", ... or "your daw" when we can't tell
static const juce::String& hostName()
{
    static const juce::String name = []
    {
        if (juce::PluginHostType::getPluginLoadedAs() == juce::AudioProcessor::wrapperType_Standalone) return juce::String ("your daw");
        const auto d = juce::String (juce::PluginHostType().getHostDescription()).toLowerCase();
        if (d.contains ("fruity") || d.contains ("fl studio")) return juce::String ("fl studio");
        return d.isEmpty() || d.contains ("unknown") ? juce::String ("your daw") : d;
    }();
    return name;
}

// export what you'd hear and hand it to the os as a file drag (fl: channel rack = sampler, playlist = audio clip)
static bool startExternalDrag (Engine& engine, juce::Component* source, std::function<void (const juce::String&, bool)> onMessage,
                               std::function<void()> onDone)
{
    juce::String err;
    auto file = engine.exportCurrent (err);
    if (! file.existsAsFile())
    {
        if (onMessage) onMessage (err, true);
        return false;
    }
    if (onMessage) onMessage (hostName() == "fl studio" ? "drop on channel rack = sampler  /  playlist = audio clip"
                                                        : "drop it on a track or sampler", false);
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, source, onDone);
    return true;
}

//==============================================================================
void WaveformView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.75f);
    g.setColour (col::waveBg);
    g.fillRoundedRectangle (r, 9.0f);

    if (engine.full != nullptr)
    {
        const auto& buf = *engine.full;
        const int w = getWidth();
        if (peakVersion != engine.renderVersion || peakWidth != w)
        {
            peaks.assign ((size_t) w, 0.0f);
            const int len = buf.getNumSamples();
            for (int x = 0; x < w; ++x)
            {
                const int a = (int) ((juce::int64) x * len / w), b = juce::jmax (a + 1, (int) ((juce::int64) (x + 1) * len / w));
                float m = 0;
                const int step = juce::jmax (1, (b - a) / 256);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float* d = buf.getReadPointer (ch);
                    for (int i = a; i < juce::jmin (b, len); i += step) m = juce::jmax (m, std::abs (d[i]));
                }
                peaks[(size_t) x] = juce::jmin (1.0f, m);
            }
            peakVersion = engine.renderVersion; peakWidth = w;
        }

        const bool sel = engine.hasSelection();
        const float sx = engine.selStart * w, ex = engine.selEnd * w;
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (r, 9.0f);
        g.reduceClipRegion (clip);

        if (sel)
        {
            g.setColour (juce::Colours::black.withAlpha (0.035f));
            g.fillRect (r);
            g.setColour (juce::Colours::white);
            g.fillRect (sx, 0.0f, ex - sx, (float) getHeight());
        }

        const float mid = r.getCentreY(), amp = r.getHeight() * 0.43f;
        g.setColour (col::wave.withAlpha (engine.isStretching() ? 0.35f : 1.0f));
        for (int x = 0; x < w; ++x)
        {
            const float hgt = juce::jmax (0.6f, peaks[(size_t) x] * amp);
            g.fillRect ((float) x, mid - hgt, 1.0f, hgt * 2.0f);
        }

        if (sel)
        {
            g.setColour (col::text);
            g.fillRect (sx - 1.0f, 0.0f, 2.0f, (float) getHeight());
            g.fillRect (ex - 1.0f, 0.0f, 2.0f, (float) getHeight());
        }

        if (engine.playing.load() && engine.output != nullptr)
        {
            const double fullLen = buf.getNumSamples();
            const double start = sel ? engine.selStart * fullLen : 0.0;
            const float px = (float) ((start + engine.playPos.load()) / fullLen * w);
            g.setColour (juce::Colour (0xff3d6fd6));
            g.fillRect (px - 0.75f, 0.0f, 1.5f, (float) getHeight());
        }

        if (engine.isStretching())
        {
            g.setColour (col::text);
            g.setFont (mono (12.5f, true));
            g.drawText ("processing...", getLocalBounds(), juce::Justification::centred);
        }
    }

    g.setColour (col::border);
    g.drawRoundedRectangle (r, 9.0f, 1.1f);
}

bool WaveformView::insideSelection (float x) const
{
    if (! engine.hasSelection()) return false;
    const float n = toNorm (x);
    return n >= engine.selStart && n <= engine.selEnd;
}

void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (insideSelection ((float) e.x) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::IBeamCursor);
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    downX = (float) e.x;
    dragging = false;
    dragOutStarted = false;
    dragOut = insideSelection (downX); // grabbing the selected part drags it out, like edison
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (! engine.hasSample()) return;
    if (std::abs (e.x - downX) <= 4 && std::abs (e.getDistanceFromDragStartY()) <= 4) return;
    dragging = true;
    if (dragOut)
    {
        if (dragOutStarted) return;
        dragOutStarted = true;
        juce::Component::SafePointer<WaveformView> safe (this);
        startExternalDrag (engine, this, onMessage, [safe] { if (safe != nullptr) safe->dragOutStarted = false; });
        return;
    }
    engine.setSelection (toNorm (downX), toNorm ((float) e.x));
}

void WaveformView::mouseUp (const juce::MouseEvent& e)
{
    if (! engine.hasSample() || dragging) return;
    const float x = toNorm ((float) e.x);
    if (engine.hasSelection() && ! insideSelection ((float) e.x)) engine.setSelection (0, 0);
    if (engine.output != nullptr)
    {
        // inside a selection: play the selection from its start; otherwise play from the click
        const float rel = engine.hasSelection() ? 0.0f : x;
        engine.playPos.store (rel * engine.output->getNumSamples());
        engine.playing.store (true);
    }
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent&) { engine.setSelection (0, 0); }

//==============================================================================
void DragZone::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool over = isMouseOver();
    const bool ready = engine.hasSample();
    if (over)
    {
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.fillRoundedRectangle (r, 11.0f);
    }
    juce::Path p; p.addRoundedRectangle (r, 11.0f);
    juce::Path dashed; const float dashes[] = { 7.0f, 5.0f };
    juce::PathStrokeType (1.6f).createDashedStroke (dashed, p, dashes, 2);
    g.setColour (over ? col::dim : col::faint.withAlpha (0.8f));
    g.fillPath (dashed);

    auto text = getLocalBounds().reduced (10, 8);
    g.setColour (col::text);
    g.setFont (mono (14.0f));
    if (ready)
    {
        g.drawText (engine.isStretching() ? "processing..." : "drag sample into " + hostName(), text.removeFromTop (text.getHeight() / 2 + 6), juce::Justification::centredBottom);
        g.setColour (col::dim);
        g.setFont (mono (11.5f));
        g.drawText ("or click to load a different file", text.withTrimmedTop (4), juce::Justification::centredTop);
    }
    else
    {
        g.drawText ("click to load a sample", text.removeFromTop (text.getHeight() / 2 + 6), juce::Justification::centredBottom);
        g.setColour (col::dim);
        g.setFont (mono (11.5f));
        g.drawText ("or drop one anywhere on here", text.withTrimmedTop (4), juce::Justification::centredTop);
    }
}

void DragZone::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() >= 5) wasDragged = true;
    if (! engine.hasSample() || started || e.getDistanceFromDragStart() < 5) return;
    started = true;
    juce::Component::SafePointer<DragZone> safe (this);
    if (! startExternalDrag (engine, this, onMessage, [safe] { if (safe != nullptr) safe->started = false; }))
        started = false;
}

void DragZone::mouseUp (const juce::MouseEvent& e)
{
    const bool click = ! wasDragged && e.getDistanceFromDragStart() < 5 && getLocalBounds().contains (e.getPosition());
    wasDragged = false;
    if (click && onClick) onClick();
}

//==============================================================================
void NuleaLink::paint (juce::Graphics& g)
{
    const bool over = isMouseOver();
    g.setColour (col::text);
    g.setFont (mono (13.0f, true));
    g.drawText ("nulea", getLocalBounds(), juce::Justification::centredRight);
    if (over)
    {
        const int tw = mono (13.0f, true).getStringWidth ("nulea");
        g.fillRect (getWidth() - tw, getHeight() / 2 + 8, tw, 1);
    }
}

void NuleaLink::mouseUp (const juce::MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()))
        juce::URL ("https://soundcloud.com/nulea").launchInDefaultBrowser();
}

//==============================================================================
SetupPanel::SetupPanel (Engine& e) : engine (e)
{
    buildBtn.onClick = [this]
    {
        if (engine.isBusy()) engine.cancel();
        else engine.downloadTools (false);
    };
    folderBtn.onClick = [this] { engine.binDir().createDirectory(); engine.binDir().startAsProcess(); };
    addAndMakeVisible (buildBtn);
    addAndMakeVisible (folderBtn);
}

void SetupPanel::refresh()
{
    buildBtn.setButtonText (engine.isBusy() ? "cancel" : "build");
    repaint();
}

void SetupPanel::resized()
{
    auto r = getLocalBounds().reduced (26, 22);
    auto bottom = r.removeFromBottom (34);
    buildBtn.setBounds (bottom.withSizeKeepingCentre (150, 34).translated (0, -48));
    folderBtn.setBounds (bottom.withSizeKeepingCentre (150, 28));
}

void SetupPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.6f);
    g.setColour (col::card);
    g.fillRoundedRectangle (r, 16.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (r, 16.0f, 1.2f);

    auto c = getLocalBounds().reduced (26, 22);
    g.setColour (col::text);
    g.setFont (mono (17.0f, true));
    g.drawText ("one-time setup", c.removeFromTop (26), juce::Justification::centred);
    c.removeFromTop (10);

    g.setFont (mono (12.5f));
    g.setColour (col::dim);
    g.drawFittedText ("to grab audio from links, halosampler needs 3 free tools.\n"
                      "hit build once and it's done forever - you won't see this again.",
                      c.removeFromTop (40), juce::Justification::centred, 3);
    c.removeFromTop (12);

    struct Row { const char* name; const char* what; };
    const Row rows[] = { { "yt-dlp", "the downloader" }, { "ffmpeg", "turns it into wav / mp3" }, { "deno", "youtube needs this now" } };
    auto list = c.removeFromTop (78).withSizeKeepingCentre (380, 78);
    for (auto& row : rows)
    {
        auto line = list.removeFromTop (26);
        const bool ok = engine.findTool (row.name).existsAsFile();
        g.setColour (ok ? juce::Colour (0xff2e7d4f) : col::faint);
        g.fillEllipse ((float) line.getX(), line.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (col::text);
        g.setFont (mono (13.0f, true));
        g.drawText (row.name, line.getX() + 18, line.getY(), 80, line.getHeight(), juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (mono (12.5f));
        g.drawText (ok ? juce::String ("ready") : juce::String (row.what), line.getX() + 100, line.getY(), 280, line.getHeight(), juce::Justification::centredLeft);
    }
    c.removeFromTop (8);

    g.setColour (col::faint);
    g.setFont (mono (11.0f));
    g.drawFittedText (SETUP_SIZE " from github, nothing gets installed system-wide.\n"
                      "every file is checked against its published sha-256 before it's used.",
                      c.removeFromTop (32), juce::Justification::centred, 2);

    // progress / status above the build button
    auto st = buildBtn.getBounds().translated (0, -34).withHeight (18).withSizeKeepingCentre (getWidth() - 60, 18);
    if (engine.isBusy() || engine.statusIsError)
    {
        g.setFont (mono (12.0f));
        g.setColour (engine.statusIsError ? col::error : col::text);
        g.drawText (engine.status, st, juce::Justification::centred, true);
    }
    if (engine.isBusy() && engine.progress >= 0.0f)
    {
        auto bar = st.translated (0, 20).withSizeKeepingCentre (260, 4).toFloat();
        g.setColour (col::softLine); g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (col::text); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, engine.progress)), 2.0f);
    }
}

//==============================================================================
void Page::paintFrame (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.75f);
    g.setColour (juce::Colours::black.withAlpha (0.06f));
    g.fillRoundedRectangle (r.translated (0, 2), 14.0f);
    g.setColour (col::card);
    g.fillRoundedRectangle (r, 14.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (r, 14.0f, 1.2f);
    g.setColour (col::text);
    g.setFont (mono (16.0f, true));
    g.drawText (title, 22, 16, 300, 22, juce::Justification::centredLeft);
    g.fillRect (22, 41, 26, 2);

    // status line at the bottom so button clicks always show what happened
    auto st = getLocalBounds().reduced (20, 10).removeFromBottom (18);
    g.setFont (mono (11.5f));
    g.setColour (engine.statusIsError ? col::error : col::dim);
    g.drawText (engine.status, st, juce::Justification::centredLeft, true);
    if (engine.progress >= 0.0f)
    {
        auto bar = st.removeFromRight (120).withSizeKeepingCentre (120, 4).toFloat();
        g.setColour (col::softLine); g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (col::text); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, engine.progress)), 2.0f);
    }
}

HistoryPage::HistoryPage (Engine& e) : Page ("history", e)
{
    list.setModel (this);
    list.setRowHeight (46);
    addAndMakeVisible (list);
}

void HistoryPage::resized()
{
    resizedFrame();
    list.setBounds (content().withTrimmedTop (6));
}

void HistoryPage::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool)
{
    if (! juce::isPositiveAndBelow (row, engine.library.size())) return;
    const auto& e = engine.library.getReference (row);
    const bool current = e.id == engine.currentId;
    auto r = juce::Rectangle<float> (0, 2, (float) w - 2, (float) h - 4);
    g.setColour (current ? juce::Colours::white : col::field.withAlpha (0.6f));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (current ? col::dim : col::softLine);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

    g.setColour (col::text);
    g.setFont (mono (13.0f, current));
    g.drawText (e.title, 12, 6, w - 56, 18, juce::Justification::centredLeft, true);

    KeyResult k; k.pitchClass = e.keyPc; k.minor = e.keyMinor;
    juce::StringArray bits;
    bits.add (fmtTime (e.duration));
    if (e.bpm > 0) bits.add (fmtBpm (e.bpm, 0) + " bpm");
    if (k.valid()) bits.add (k.shortName());
    const auto days = (juce::Time::currentTimeMillis() - e.added) / (1000LL * 60 * 60 * 24);
    bits.add (days <= 0 ? "today" : juce::String (days) + "d ago");
    if (e.url.isEmpty()) bits.add ("local file");
    g.setColour (col::dim);
    g.setFont (mono (11.5f));
    g.drawText (bits.joinIntoString (u8 ("  \xc2\xb7  ")), 12, 24, w - 56, 16, juce::Justification::centredLeft, true);

    g.setColour (col::faint);
    g.setFont (mono (16.0f));
    g.drawText (u8 ("\xc3\x97"), w - 38, 0, 28, h, juce::Justification::centred);
}

void HistoryPage::listBoxItemClicked (int row, const juce::MouseEvent& ev)
{
    if (! juce::isPositiveAndBelow (row, engine.library.size())) return;
    const auto e = engine.library[row];
    if (ev.x > list.getWidth() - 44) { engine.removeFromLibrary (e.id); refresh(); return; }
    engine.loadEntry (e);
    if (onLoaded) onLoaded();
}

//==============================================================================
BpmKeyPage::BpmKeyPage (HaloProcessor& p) : Page ("bpm / key", p.engine), proc (p)
{
    for (auto* b : { &fileBtn, &liveBtn, &halfBtn, &dblBtn, &copyBtn }) addAndMakeVisible (b);
    fileBtn.onClick = [this] { liveMode = false; refresh(); };
    liveBtn.onClick = [this] { liveMode = true; refresh(); };
    halfBtn.onClick = [this] { mult = mult < 0.75 ? 1.0 : 0.5; refresh(); };
    dblBtn.onClick  = [this] { mult = mult > 1.5 ? 1.0 : 2.0; refresh(); };
    copyBtn.onClick = [this]
    {
        auto k = liveMode ? engine.liveKey : engine.displayKey();
        if (k.valid()) juce::SystemClipboard::copyTextToClipboard (k.longName());
        copyBtn.setButtonText ("copied");
        juce::Timer::callAfterDelay (1200, [safe = juce::Component::SafePointer<BpmKeyPage> (this)] { if (safe) safe->copyBtn.setButtonText ("copy"); });
    };
    refresh();
}

void BpmKeyPage::refresh()
{
    fileBtn.setToggleState (! liveMode, juce::dontSendNotification);
    liveBtn.setToggleState (liveMode, juce::dontSendNotification);
    halfBtn.setToggleState (mult < 0.75, juce::dontSendNotification);
    dblBtn.setToggleState (mult > 1.5, juce::dontSendNotification);
    repaint();
}

void BpmKeyPage::resized()
{
    resizedFrame();
    auto c = content();
    auto row = c.removeFromTop (28);
    fileBtn.setBounds (row.removeFromLeft (70));
    row.removeFromLeft (8);
    liveBtn.setBounds (row.removeFromLeft (70));
    c.removeFromTop (34);
    auto cards = c.removeFromTop (140);
    tempoCard = cards.removeFromLeft (cards.getWidth() / 2 - 6);
    cards.removeFromLeft (12);
    keyCard = cards;
    c.removeFromTop (12);
    tuneCard = c.removeFromTop (118);
    halfBtn.setBounds (tempoCard.getRight() - 84, tempoCard.getY() + 10, 34, 24);
    dblBtn.setBounds (tempoCard.getRight() - 44, tempoCard.getY() + 10, 34, 24);
    copyBtn.setBounds (tuneCard.getRight() - 74, tuneCard.getBottom() - 36, 62, 26);
}

void BpmKeyPage::paint (juce::Graphics& g)
{
    paintFrame (g);
    auto& e = engine;
    const bool live = liveMode;
    const double bpm = (live ? (e.liveTempo.valid ? e.liveTempo.bpm : 0.0) : e.displayTempo()) * mult;
    const auto key = live ? e.liveKey : e.displayKey();
    const float tConf = live ? e.liveTempo.confidence : e.fileTempo.confidence;
    const float kConf = live ? e.liveKey.confidence : e.fileKey.confidence;

    auto c = content();
    c.removeFromTop (34);
    g.setFont (mono (12.0f));
    juce::String source;
    if (live) source = e.liveHasSignal ? "live - listening to what plays through this mixer track"
                                       : "live - nothing playing. put me on the master + hit play";
    else source = e.hasSample() ? "loaded track - analysed from the full file" : "no track loaded";
    g.setColour (live && e.liveHasSignal ? juce::Colour (0xff2e9d57) : col::faint);
    g.fillEllipse ((float) c.getX(), c.getY() + 5.0f, 7, 7);
    g.setColour (col::dim);
    g.drawText (source, c.getX() + 14, c.getY(), c.getWidth() - 14, 16, juce::Justification::centredLeft, true);

    auto card = [&] (juce::Rectangle<int> r)
    {
        g.setColour (col::field);
        g.fillRoundedRectangle (r.toFloat(), 11.0f);
        g.setColour (col::border);
        g.drawRoundedRectangle (r.toFloat().reduced (0.6f), 11.0f, 1.1f);
    };
    auto meter = [&] (juce::Rectangle<int> r, float v)
    {
        auto m = juce::Rectangle<float> ((float) r.getX() + 14, (float) r.getBottom() - 14, (float) r.getWidth() - 28, 3);
        g.setColour (col::softLine); g.fillRoundedRectangle (m, 1.5f);
        g.setColour (col::dim); g.fillRoundedRectangle (m.withWidth (m.getWidth() * juce::jlimit (0.0f, 1.0f, v)), 1.5f);
    };

    card (tempoCard);
    g.setColour (col::dim); g.setFont (mono (12.0f));
    g.drawText ("tempo", tempoCard.getX() + 14, tempoCard.getY() + 12, 80, 16, juce::Justification::centredLeft);
    g.setColour (col::text); g.setFont (mono (42.0f, true));
    g.drawText (fmtBpm (bpm, 0), tempoCard.getX() + 14, tempoCard.getY() + 36, tempoCard.getWidth() - 64, 48, juce::Justification::centredLeft);
    g.setColour (col::dim); g.setFont (mono (12.5f));
    g.drawText ("bpm", tempoCard.getRight() - 54, tempoCard.getY() + 54, 40, 18, juce::Justification::centredRight);
    g.drawText ("half " + fmtBpm (bpm / 2) + "   double " + fmtBpm (bpm * 2),
                tempoCard.getX() + 14, tempoCard.getY() + 88, tempoCard.getWidth() - 28, 16, juce::Justification::centredLeft);
    g.setColour (col::faint); g.setFont (mono (11.0f));
    g.drawText ("exact " + fmtBpm (bpm, 3), tempoCard.getX() + 14, tempoCard.getY() + 105, tempoCard.getWidth() - 28, 14, juce::Justification::centredLeft);
    meter (tempoCard, bpm > 0 ? tConf : 0.0f);

    card (keyCard);
    g.setColour (col::dim); g.setFont (mono (12.0f));
    g.drawText ("key", keyCard.getX() + 14, keyCard.getY() + 12, 80, 16, juce::Justification::centredLeft);
    g.setColour (col::text); g.setFont (mono (34.0f, true));
    g.drawText (key.shortName(), keyCard.getX() + 14, keyCard.getY() + 38, keyCard.getWidth() - 28, 44, juce::Justification::centredLeft);
    g.setColour (col::dim); g.setFont (mono (12.5f));
    g.drawText ("camelot " + key.camelot(), keyCard.getX() + 14, keyCard.getY() + 88, keyCard.getWidth() - 28, 16, juce::Justification::centredLeft);
    g.setColour (col::faint); g.setFont (mono (11.0f));
    g.drawText ("relative " + key.relativeName(), keyCard.getX() + 14, keyCard.getY() + 105, keyCard.getWidth() - 28, 14, juce::Justification::centredLeft);
    meter (keyCard, key.valid() ? kConf : 0.0f);

    card (tuneCard);
    g.setColour (col::dim); g.setFont (mono (12.0f));
    g.drawText ("autotune", tuneCard.getX() + 14, tuneCard.getY() + 12, 100, 16, juce::Justification::centredLeft);
    g.setColour (col::text); g.setFont (mono (15.0f, true));
    g.drawText ("key " + key.noteName() + "      scale " + (key.valid() ? (key.minor ? "minor" : "major") : juce::String ("-")),
                tuneCard.getX() + 14, tuneCard.getY() + 34, tuneCard.getWidth() - 28, 20, juce::Justification::centredLeft);
    g.setColour (col::dim); g.setFont (mono (11.5f));
    juce::String tip = "set the same key + scale in auto-tune, graillon, pitcher, melodyne...\n";
    tip << "only major/minor? " << key.relativeName() << " = same notes";
    g.drawFittedText (tip, tuneCard.getX() + 14, tuneCard.getY() + 62, tuneCard.getWidth() - 100, 44, juce::Justification::topLeft, 3);
}

//==============================================================================
VideoPage::VideoPage (Engine& e) : Page ("type beat video", e)
{
    formats.registerBasicFormats();
    for (auto* b : { &useLoadedBtn, &pickAudioBtn, &pickCoverBtn, &watermarkBtn, &copyTitle, &copyDesc, &copyTags, &makeBtn, &uploadBtn })
        addAndMakeVisible (b);

    setupEditor (artists, false, "nulea");
    setupEditor (beatName, false, "happy days");
    setupEditor (producer, false, "your producer name");
    setupEditor (title, false, "");
    setupEditor (desc, true, "");
    setupEditor (tags, false, "");

    settingText = true;
    artists.setText (engine.videoArtists, false);
    producer.setText (engine.producerName, false);
    settingText = false;

    auto inputsChanged = [this]
    {
        if (settingText) return;
        engine.videoArtists = artists.getText().trim();
        engine.producerName = producer.getText().trim();
        engine.saveSettings();
        regenerate();
    };
    artists.onTextChange = inputsChanged;
    beatName.onTextChange = inputsChanged;
    producer.onTextChange = inputsChanged;
    auto edited = [this] (juce::TextEditor& te, bool& flag)
    {
        te.onTextChange = [this, &te, &flag]
        {
            if (settingText) return;
            flag = te.getText().trim().isNotEmpty();
            if (! flag) regenerate();
        };
    };
    edited (title, titleEdited);
    edited (desc, descEdited);
    edited (tags, tagsEdited);

    auto copy = [this] (juce::TextEditor& te, Pill& b)
    {
        juce::SystemClipboard::copyTextToClipboard (te.getText());
        b.setButtonText ("copied");
        juce::Timer::callAfterDelay (1200, [safe = juce::Component::SafePointer<Pill> (&b)] { if (safe) safe->setButtonText ("copy"); });
    };
    copyTitle.onClick = [this, copy] { copy (title, copyTitle); };
    copyDesc.onClick  = [this, copy] { copy (desc, copyDesc); };
    copyTags.onClick  = [this, copy] { copy (tags, copyTags); };

    useLoadedBtn.onClick = [this] { useLoaded = true; audioFile = juce::File(); refresh(); regenerate(); };
    pickAudioBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("pick the beat", engine.exportDir(), "*.wav;*.mp3;*.flac;*.aif;*.aiff;*.ogg;*.m4a");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) setAudio (fc.getResult()); });
    };
    pickCoverBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("pick a cover image", juce::File::getSpecialLocation (juce::File::userPicturesDirectory), "*.png;*.jpg;*.jpeg;*.gif");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) setCover (fc.getResult()); });
    };
    watermarkBtn.onClick = [this] { engine.videoWatermark = ! engine.videoWatermark; engine.saveSettings(); refresh(); };
    resBox.addItemList (Engine::videoSizeNames(), 1);
    resBox.setSelectedItemIndex (engine.videoRes, juce::dontSendNotification);
    resBox.onChange = [this] { engine.videoRes = resBox.getSelectedItemIndex(); engine.saveSettings(); repaint(); };
    addAndMakeVisible (resBox);
    makeBtn.onClick = [this] { if (engine.isBusy()) engine.cancel(); else make(); };
    // youtube's upload page can't be filled in from outside, so this button walks you through it:
    // open + copy title -> copy description -> copy tags
    uploadBtn.onClick = [this]
    {
        auto say = [this] (const juce::String& m, bool err = false) { engine.status = m; engine.statusIsError = err; ++engine.changeCounter; repaint(); };
        if (! engine.lastVideo.existsAsFile()) { say ("make the video first", true); return; }
        if (uploadStep == 0 || uploadStep == 3)
        {
            juce::SystemClipboard::copyTextToClipboard (title.getText());
            engine.lastVideo.revealToUser();
            juce::URL ("https://www.youtube.com/upload").launchInDefaultBrowser();
            uploadStep = 1;
            say ("1/3 title copied - drag the video into youtube, paste the title, then come back");
        }
        else if (uploadStep == 1)
        {
            juce::SystemClipboard::copyTextToClipboard (desc.getText());
            uploadStep = 2;
            say ("2/3 description copied - paste it into youtube's description box");
        }
        else
        {
            juce::SystemClipboard::copyTextToClipboard (tags.getText());
            uploadStep = 3;
            say ("3/3 tags copied - youtube: 'show more' > tags > paste. done!");
        }
        refresh();
    };
    regenerate();
    refresh();
}

VideoPage::~VideoPage() = default;

void VideoPage::setupEditor (juce::TextEditor& te, bool multiLine, const juce::String& placeholder)
{
    te.setMultiLine (multiLine, true);
    te.setReturnKeyStartsNewLine (multiLine);
    te.setScrollbarsShown (multiLine);
    te.setFont (mono (12.5f));
    te.setIndents (8, multiLine ? 6 : 0);
    if (! multiLine) te.setJustification (juce::Justification::centredLeft);
    te.setTextToShowWhenEmpty (placeholder, col::faint);
    addAndMakeVisible (te);
}

void VideoPage::setCover (const juce::File& f)
{
    auto img = juce::ImageFileFormat::loadFrom (f);
    if (! img.isValid()) { engine.status = "can't open that image"; engine.statusIsError = true; ++engine.changeCounter; return; }
    cover = img;
    coverFile = f;
    refresh();
}

void VideoPage::setAudio (const juce::File& f)
{
    audioFile = f;
    useLoaded = false;
    regenerate();
    refresh();
}

juce::String VideoPage::beatNameOrTitle() const
{
    auto n = beatName.getText().trim();
    if (n.isNotEmpty()) return n;
    if (! useLoaded && audioFile.existsAsFile()) return audioFile.getFileNameWithoutExtension();
    return engine.hasSample() ? engine.title : juce::String ("untitled");
}

void VideoPage::regenerate()
{
    const auto a = artists.getText().trim();
    const auto name = beatNameOrTitle();
    const auto prod = producer.getText().trim();

    juce::String t = "[FREE] " + (a.isNotEmpty() ? a + " " : juce::String()) + "Type Beat - \"" + name + "\"";

    juce::String bpmKey;
    if (useLoaded && engine.hasSample())
    {
        if (engine.fileTempo.valid) bpmKey << juce::roundToInt (engine.displayTempo()) << " bpm";
        if (engine.fileKey.valid()) bpmKey << (bpmKey.isEmpty() ? "" : " | ") << engine.displayKey().longName();
    }

    juce::String d;
    d << (a.isNotEmpty() ? a + " type beat" : juce::String ("type beat")) << " - \"" << name << "\"\n";
    if (bpmKey.isNotEmpty()) d << bpmKey << "\n";
    if (prod.isNotEmpty()) d << "prod. " << prod << "\n";
    d << "\nfree for non-profit use only";
    if (prod.isNotEmpty()) d << " - credit (prod. " << prod << ")";
    d << "\nfor leases / exclusives, dm me\n\n#typebeat";
    juce::StringArray names;
    names.addTokens (a.replace (" x ", ",").replace (" X ", ",").replace ("&", ","), ",", "");
    names.trim(); names.removeEmptyStrings();
    for (auto& n : names) d << " #" << n.removeCharacters (" ").toLowerCase() << "typebeat";

    juce::StringArray tg;
    for (auto& n : names) { tg.add (n + " type beat"); tg.add ("free " + n + " type beat"); }
    if (names.size() > 1) tg.add (a + " type beat");
    tg.add ("type beat"); tg.add ("free type beat");
    if (useLoaded && engine.hasSample() && engine.fileTempo.valid) tg.add (juce::String (juce::roundToInt (engine.displayTempo())) + " bpm type beat");
    if (prod.isNotEmpty()) { tg.add (prod); tg.add ("prod " + prod); }
    juce::String tagText;
    for (auto& x : tg) { if (tagText.length() + x.length() + 2 > 480) break; tagText << (tagText.isEmpty() ? "" : ", ") << x.toLowerCase(); }

    settingText = true;
    if (! titleEdited) title.setText (t.substring (0, 100), false);
    if (! descEdited) desc.setText (d, false);
    if (! tagsEdited) tags.setText (tagText, false);
    settingText = false;
}

void VideoPage::refresh()
{
    useLoadedBtn.setToggleState (useLoaded, juce::dontSendNotification);
    pickAudioBtn.setToggleState (! useLoaded, juce::dontSendNotification);
    watermarkBtn.setToggleState (engine.videoWatermark, juce::dontSendNotification);
    watermarkBtn.setButtonText (engine.videoWatermark ? "watermark on" : "watermark off");
    makeBtn.setButtonText (engine.isBusy() ? "cancel" : "make video");
    uploadBtn.setEnabled (engine.lastVideo.existsAsFile());
    if (engine.lastVideo != lastVideoSeen) { lastVideoSeen = engine.lastVideo; uploadStep = 0; }
    const char* stepText[] = { "open youtube upload", "next: copy description", "next: copy tags", "open youtube upload again" };
    uploadBtn.setButtonText (stepText[juce::jlimit (0, 3, uploadStep)]);
    if (engine.currentId != lastLoadedId) { lastLoadedId = engine.currentId; if (useLoaded) regenerate(); }
    repaint();
}

juce::Image VideoPage::renderFrame() const
{
    const auto sz = Engine::videoSize (engine.videoRes);
    const int W = sz.x, H = sz.y;
    const float k = (float) juce::jmin (W, H) / 1080.0f; // scale text with the frame
    juce::Image img (juce::Image::RGB, W, H, true);
    juce::Graphics g (img);
    g.fillAll (juce::Colours::black);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    if (cover.isValid())
        g.drawImage (cover, juce::Rectangle<float> (0, 0, (float) W, (float) H), juce::RectanglePlacement::centred);
    else
    {
        g.setColour (juce::Colours::white);
        g.drawEllipse (W * 0.5f - 120 * k, H * 0.5f - 140 * k, 240 * k, 64 * k, 10.0f * k);
        g.setFont (juce::Font (64.0f * k, juce::Font::bold));
        g.drawFittedText (beatNameOrTitle(), juce::Rectangle<int> ((int) (80 * k), (int) (H * 0.5f - 20 * k), W - (int) (160 * k), (int) (160 * k)),
                          juce::Justification::centred, 2);
    }
    if (engine.videoWatermark)
    {
        const juce::String wm = "uploaded in HD @ halosampler";
        g.setFont (juce::Font (36.0f * k, juce::Font::bold));
        auto area = juce::Rectangle<int> (0, (int) (14 * k), W - (int) (26 * k), (int) (48 * k));
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawText (wm, area.translated ((int) juce::jmax (1.0f, 2 * k), (int) juce::jmax (1.0f, 2 * k)), juce::Justification::centredRight);
        g.setColour (juce::Colours::white);
        g.drawText (wm, area, juce::Justification::centredRight);
    }
    return img;
}

void VideoPage::make()
{
    auto tmpDir = juce::File::getSpecialLocation (juce::File::tempDirectory);
    juce::File audio;
    double seconds = 0;

    if (useLoaded)
    {
        if (! engine.hasSample() || engine.output == nullptr) { engine.status = "load a beat first (or pick audio)"; engine.statusIsError = true; ++engine.changeCounter; return; }
        if (engine.isStretching()) { engine.status = "still processing - one sec"; engine.statusIsError = true; ++engine.changeCounter; return; }
        audio = tmpDir.getChildFile ("halosampler_video_audio.wav");
        audio.deleteFile();
        juce::WavAudioFormat wav;
        auto* stream = new juce::FileOutputStream (audio);
        std::unique_ptr<juce::AudioFormatWriter> w (stream->openedOk() ? wav.createWriterFor (stream, engine.fileRate, 2, 24, {}, 0) : nullptr);
        if (w == nullptr) { delete stream; engine.status = "couldn't write temp audio"; engine.statusIsError = true; ++engine.changeCounter; return; }
        w->writeFromAudioSampleBuffer (*engine.output, 0, engine.output->getNumSamples());
        w.reset();
        seconds = engine.output->getNumSamples() / engine.fileRate;
    }
    else
    {
        if (! audioFile.existsAsFile()) { engine.status = "pick an audio file"; engine.statusIsError = true; ++engine.changeCounter; return; }
        audio = audioFile;
        if (std::unique_ptr<juce::AudioFormatReader> r { formats.createReaderFor (audioFile) })
            seconds = r->lengthInSamples / r->sampleRate;
    }

    auto frame = tmpDir.getChildFile ("halosampler_video_frame.png");
    frame.deleteFile();
    {
        juce::FileOutputStream fo (frame);
        juce::PNGImageFormat png;
        if (! fo.openedOk() || ! png.writeImageToStream (renderFrame(), fo)) { engine.status = "couldn't write the frame"; engine.statusIsError = true; ++engine.changeCounter; return; }
    }

    auto name = title.getText().replaceCharacter ('"', '\'').removeCharacters ("\\\\/:*?<>|").trim();
    if (name.isEmpty()) name = "type beat";
    auto out = engine.videoDir().getChildFile (name.substring (0, 90) + ".mp4").getNonexistentSibling (false);

    juce::Component::SafePointer<VideoPage> safe (this);
    engine.makeVideo (frame, audio, out, seconds, [safe] (juce::File) { if (safe) safe->refresh(); });
    refresh();
}

void VideoPage::resized()
{
    resizedFrame();
    auto c = content();
    previewArea = c.withSize (124, 124);
    const int rx = c.getX() + 138, rw = c.getRight() - rx;
    useLoadedBtn.setBounds (rx, c.getY() + 18, 120, 26);
    pickAudioBtn.setBounds (rx + 128, c.getY() + 18, 110, 26);
    pickCoverBtn.setBounds (rx, c.getY() + 66, 120, 26);
    watermarkBtn.setBounds (rx + 128, c.getY() + 66, 140, 26);
    producer.setBounds (rx + 46, c.getY() + 98, 140, 26);
    resBox.setBounds (rx + 196, c.getY() + 98, rw - 196, 26);

    const int half = (c.getWidth() - 10) / 2;
    artists.setBounds (c.getX(), c.getY() + 152, half, 26);
    beatName.setBounds (c.getX() + half + 10, c.getY() + 152, half, 26);
    title.setBounds (c.getX(), c.getY() + 200, c.getWidth() - 64, 26);
    copyTitle.setBounds (c.getRight() - 56, c.getY() + 200, 56, 26);
    desc.setBounds (c.getX(), c.getY() + 246, c.getWidth() - 64, 66);
    copyDesc.setBounds (c.getRight() - 56, c.getY() + 246, 56, 26);
    tags.setBounds (c.getX(), c.getY() + 332, c.getWidth() - 64, 26);
    copyTags.setBounds (c.getRight() - 56, c.getY() + 332, 56, 26);
    makeBtn.setBounds (c.getX(), c.getY() + 370, 150, 30);
    uploadBtn.setBounds (c.getX() + 160, c.getY() + 370, juce::jmin (220, c.getWidth() - 160), 30);
}

void VideoPage::paint (juce::Graphics& g)
{
    paintFrame (g);
    auto c = content();

    // preview of the actual frame (16:9 letterbox in a square)
    auto pv = previewArea.toFloat();
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (pv, 8.0f);
    const auto vs = Engine::videoSize (engine.videoRes);
    const float aspect = (float) vs.x / (float) vs.y;
    auto frameArea = aspect >= 1.0f ? pv.withSizeKeepingCentre (pv.getWidth(), pv.getWidth() / aspect)
                                    : pv.withSizeKeepingCentre (pv.getHeight() * aspect, pv.getHeight());
    g.setColour (juce::Colour (0xff111111));
    g.fillRect (frameArea);
    if (cover.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (cover, frameArea, juce::RectanglePlacement::centred);
    }
    else
    {
        g.setColour (col::faint);
        g.setFont (mono (11.0f));
        g.drawFittedText ("no cover yet\ndrop an image\non the plugin", previewArea, juce::Justification::centred, 3);
    }
    if (engine.videoWatermark)
    {
        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (juce::jmax (3.0f, frameArea.getWidth() / 36.0f), juce::Font::bold));
        g.drawText ("uploaded in HD @ halosampler", frameArea.withHeight (10.0f).reduced (3.0f, 0).translated (0, 2), juce::Justification::centredRight);
    }

    const int rx = c.getX() + 138, rw = c.getRight() - rx;
    g.setFont (mono (12.0f));
    g.setColour (col::dim);
    const juce::String audioName = useLoaded ? (engine.hasSample() ? engine.title + " (with your edits)" : juce::String ("nothing loaded"))
                                             : audioFile.getFileName();
    g.drawText ("audio: " + audioName, rx, c.getY(), rw, 16, juce::Justification::centredLeft, true);
    g.drawText ("cover: " + (coverFile.existsAsFile() ? coverFile.getFileName() : juce::String ("none (or drop an image here)")),
                rx, c.getY() + 48, rw, 16, juce::Justification::centredLeft, true);
    g.drawText ("prod.", rx, c.getY() + 98, 44, 26, juce::Justification::centredLeft);

    const int half = (c.getWidth() - 10) / 2;
    g.drawText ("type beat for", c.getX(), c.getY() + 134, half, 16, juce::Justification::centredLeft);
    g.drawText ("beat name", c.getX() + half + 10, c.getY() + 134, half, 16, juce::Justification::centredLeft);
    g.drawText ("title  (" + juce::String (title.getText().length()) + "/100)", c.getX(), c.getY() + 182, 300, 16, juce::Justification::centredLeft);
    g.drawText ("description", c.getX(), c.getY() + 228, 300, 16, juce::Justification::centredLeft);
    g.drawText ("tags", c.getX(), c.getY() + 314, 300, 16, juce::Justification::centredLeft);
}

//==============================================================================
SettingsPage::SettingsPage (Engine& e) : Page ("settings", e)
{
    for (int i = 0; i < 3; ++i)
    {
        addAndMakeVisible (fmt[i]);
        addAndMakeVisible (range[i]);
        fmt[i].onClick = [this, i] { engine.exportFormat = i; engine.saveSettings(); ++engine.changeCounter; refresh(); };
        range[i].onClick = [this, i] { engine.setBpmRange (i); refresh(); };
    }
    for (auto* b : { &libBtn, &expBtn, &binBtn, &logBtn, &toolsBtn, &freshBtn, &updateBtn }) addAndMakeVisible (b);
    auto openDir = [] (juce::File d) { d.createDirectory(); d.startAsProcess(); };
    libBtn.onClick = [this, openDir] { openDir (engine.libDir()); };
    expBtn.onClick = [this, openDir] { openDir (engine.exportDir()); };
    binBtn.onClick = [this, openDir] { openDir (engine.binDir()); };
    logBtn.onClick = [this]
    {
        if (! engine.logFile().existsAsFile()) engine.log ("log opened");
        engine.logFile().startAsProcess();
    };
    for (int i = 0; i < 5; ++i)
    {
        addAndMakeVisible (cookie[i]);
        cookie[i].onClick = [this, i] { engine.cookieBrowser = i; engine.saveSettings(); refresh(); };
    }
    toolsBtn.onClick = [this] { engine.downloadTools (false); refresh(); };
    freshBtn.onClick = [this] { engine.downloadTools (true); refresh(); };
    updateBtn.onClick = [this] { engine.updateYtDlp(); refresh(); };
    refresh();
}

void SettingsPage::refresh()
{
    for (int i = 0; i < 3; ++i)
    {
        fmt[i].setToggleState (engine.exportFormat == i, juce::dontSendNotification);
        range[i].setToggleState (engine.bpmRange == i, juce::dontSendNotification);
    }
    for (int i = 0; i < 5; ++i) cookie[i].setToggleState (engine.cookieBrowser == i, juce::dontSendNotification);
    const bool busy = engine.isBusy();
    toolsBtn.setEnabled (! busy);
    freshBtn.setEnabled (! busy);
    updateBtn.setEnabled (! busy);
    toolsBtn.setButtonText (engine.toolsReady() ? "check tools" : "set up tools");
    repaint();
}

void SettingsPage::resized()
{
    resizedFrame();
    auto c = content();
    auto rowAt = [&] (int y) { return juce::Rectangle<int> (c.getX(), c.getY() + y, c.getWidth(), 28); };
    auto r1 = rowAt (20);
    for (auto& b : fmt) { b.setBounds (r1.removeFromLeft (92)); r1.removeFromLeft (8); }
    auto r2 = rowAt (82);
    for (auto& b : range) { b.setBounds (r2.removeFromLeft (92)); r2.removeFromLeft (8); }
    auto r3 = rowAt (144);
    const int w4 = (c.getWidth() - 24) / 4;
    for (auto* b : { &libBtn, &expBtn, &binBtn, &logBtn }) { b->setBounds (r3.removeFromLeft (w4)); r3.removeFromLeft (8); }
    toolsStatusArea = juce::Rectangle<int> (c.getX(), c.getY() + 206, c.getWidth(), 18);
    auto r4 = rowAt (230);
    const int w3 = (c.getWidth() - 16) / 3;
    for (auto* b : { &toolsBtn, &freshBtn, &updateBtn }) { b->setBounds (r4.removeFromLeft (w3)); r4.removeFromLeft (8); }
    auto r5 = rowAt (292);
    const int w5 = (c.getWidth() - 32) / 5;
    for (auto& b : cookie) { b.setBounds (r5.removeFromLeft (w5)); r5.removeFromLeft (8); }
}

void SettingsPage::paint (juce::Graphics& g)
{
    paintFrame (g);
    auto c = content();
    g.setFont (mono (12.0f));
    g.setColour (col::dim);
    g.drawText ("export / drag format", c.getX(), c.getY(), 300, 16, juce::Justification::centredLeft);
    g.drawText ("bpm range - pick where your genre sits (re-checks the loaded track)", c.getX(), c.getY() + 62, c.getWidth(), 16, juce::Justification::centredLeft, true);
    g.drawText ("folders", c.getX(), c.getY() + 124, 300, 16, juce::Justification::centredLeft);
    g.drawText ("download tools - official github releases, sha-256 checked", c.getX(), c.getY() + 186, c.getWidth(), 16, juce::Justification::centredLeft, true);

    juce::StringArray parts;
    bool allOk = true;
    for (auto n : { "yt-dlp", "ffmpeg", "deno" })
    {
        const bool ok = engine.findTool (n).existsAsFile();
        allOk = allOk && ok;
        parts.add (juce::String (n) + (ok ? " ok" : " missing"));
    }
    g.setColour (allOk ? juce::Colour (0xff2e7d4f) : col::error);
    g.setFont (mono (12.0f, true));
    g.drawText (parts.joinIntoString ("    "), toolsStatusArea, juce::Justification::centredLeft);

    g.setColour (col::faint);
    g.setFont (mono (11.0f));
    juce::String notes;
    notes << "off by default. if youtube says \"confirm you're not a bot\", pick the browser\n"
          << "you're signed into youtube in. the login stays on this pc.\n"
          << "links stop working? update yt-dlp. still broken? open log.";
    g.drawFittedText (notes, c.getX(), c.getY() + 328, c.getWidth(), 44, juce::Justification::topLeft, 3);
    g.setColour (col::dim);
    g.setFont (mono (12.0f));
    g.drawText ("youtube login (only used if youtube asks)", c.getX(), c.getY() + 272, c.getWidth(), 16, juce::Justification::centredLeft);

    g.setColour (col::dim);
    g.setFont (mono (11.5f));
    g.drawText ("halosampler v" JucePlugin_VersionString, c.getX(), c.getBottom() - 18, 200, 16, juce::Justification::centredLeft);
    g.drawText ("made by nulea", c.getRight() - 200, c.getBottom() - 18, 200, 16, juce::Justification::centredRight);
}
}

//==============================================================================
using namespace halo;

HaloEditor::HaloEditor (HaloProcessor& p)
    : AudioProcessorEditor (&p), proc (p), engine (p.engine)
{
    setLookAndFeel (&laf);
    angelsLeft = juce::ImageCache::getFromMemory (BinaryData::angels_left_png, BinaryData::angels_left_pngSize);
    angelsRight = juce::ImageCache::getFromMemory (BinaryData::angels_right_png, BinaryData::angels_right_pngSize);

    linkBox.setFont (mono (14.0f));
    linkBox.setTextToShowWhenEmpty ("paste the link here", col::faint);
    linkBox.setIndents (2, 0);
    linkBox.getProperties().set ("bare", true);
    linkBox.setJustification (juce::Justification::centredLeft);
    linkBox.onReturnKey = [this] { engine.fetchUrl (linkBox.getText()); };
    addAndMakeVisible (linkBox);

    goBtn.setButtonText (u8 ("\xe2\x86\x92")); // →
    goBtn.onClick = [this]
    {
        if (engine.isBusy()) { engine.cancel(); return; }
        auto t = linkBox.getText().trim();
        if (t.isEmpty())
        {
            t = juce::SystemClipboard::getTextFromClipboard().trim();
            linkBox.setText (t, false);
        }
        engine.fetchUrl (t);
    };
    pasteBtn.onClick = [this]
    {
        auto t = juce::SystemClipboard::getTextFromClipboard().trim();
        if (! t.startsWithIgnoreCase ("http")) { showFlash ("no link on your clipboard - copy one first", true); return; }
        linkBox.setText (t, false);
        engine.fetchUrl (t);
    };
    addAndMakeVisible (goBtn);
    addAndMakeVisible (pasteBtn);
    for (int i = 0; i < 3; ++i)
    {
        addAndMakeVisible (fmt[i]);
        fmt[i].onClick = [this, i] { engine.exportFormat = i; engine.saveSettings(); refreshControls(); };
    }

    playBtn.setIcon (1);
    playBtn.onClick = [this] { engine.togglePlay(); refreshControls(); };
    addAndMakeVisible (playBtn);
    addAndMakeVisible (wave);

    loopBtn.onClick = [this] { engine.looping.store (! engine.looping.load()); refreshControls(); };
    trimBtn.onClick = [this] { engine.trimToSelection(); };
    revBtn.onClick = [this] { toggleParam ([] (EditParams& q) { q.reverse = ! q.reverse; }); };
    fadeInBtn.onClick = [this] { toggleParam ([] (EditParams& q) { q.fadeIn = ! q.fadeIn; }); };
    fadeOutBtn.onClick = [this] { toggleParam ([] (EditParams& q) { q.fadeOut = ! q.fadeOut; }); };
    normBtn.onClick = [this] { toggleParam ([] (EditParams& q) { q.normalize = ! q.normalize; }); };
    undoBtn.onClick = [this] { engine.undo(); };
    for (auto* b : { &loopBtn, &trimBtn, &revBtn, &fadeInBtn, &fadeOutBtn, &normBtn, &undoBtn }) addAndMakeVisible (b);

    volSlider.setRange (-24.0, 12.0, 0.5);
    volSlider.getProperties().set ("neutral", 0.0);
    volSlider.setDoubleClickReturnValue (true, 0.0);
    volSlider.textFromValueFunction = [] (double v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + "db"; };
    setupSlider (volSlider, [] (EditParams& q, double v) { q.volDb = (float) v; }, false);

    speedSlider.setRange (0.5, 2.0, 0.01);
    speedSlider.setSkewFactorFromMidPoint (1.0);
    speedSlider.getProperties().set ("neutral", 1.0);
    speedSlider.setDoubleClickReturnValue (true, 1.0);
    speedSlider.textFromValueFunction = [] (double v) { return juce::String (v, 2) + "x"; };
    speedSlider.valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue(); };
    setupSlider (speedSlider, [] (EditParams& q, double v) { q.speed = (float) v; }, true);

    pitchSlider.setRange (-12.0, 12.0, 1.0);
    pitchSlider.getProperties().set ("neutral", 0.0);
    pitchSlider.setDoubleClickReturnValue (true, 0.0);
    pitchSlider.textFromValueFunction = [] (double v) { return (v > 0 ? "+" : "") + juce::String ((int) v) + " st"; };
    setupSlider (pitchSlider, [] (EditParams& q, double v) { q.pitchSt = (int) v; }, true);

    pitchBtn.onClick = [this]
    {
        pitchOpen = ! pitchOpen;
        if (! pitchOpen && engine.params.pitchSt != 0)
        {
            auto q = engine.params; q.pitchSt = 0; engine.setParams (q, true);
        }
        resized();
        refreshControls();
    };
    addAndMakeVisible (pitchBtn);

    exportBtn.onClick = [this]
    {
        juce::String err;
        auto f = engine.exportCurrent (err);
        showFlash (f.existsAsFile() ? "saved " + f.getFileName() : err, ! f.existsAsFile());
        if (f.existsAsFile()) f.revealToUser(); // open the exports folder with the file selected
    };
    folderBtn.onClick = [this]
    {
        juce::String err;
        auto f = engine.exportCurrent (err);
        if (f.existsAsFile()) f.revealToUser(); else { engine.exportDir().createDirectory(); engine.exportDir().startAsProcess(); }
    };
    addAndMakeVisible (exportBtn);
    addAndMakeVisible (folderBtn);

    dragZone.onMessage = [this] (const juce::String& m, bool err) { showFlash (m, err); };
    wave.onMessage = dragZone.onMessage;
    dragZone.onClick = [this]
    {
        auto start = engine.hasSample() ? juce::File (engine.libDir()) : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
        loadChooser = std::make_unique<juce::FileChooser> ("load a sample", start, "*.wav;*.mp3;*.flac;*.aif;*.aiff;*.ogg");
        loadChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      if (fc.getResult().existsAsFile()) engine.loadLocalFile (fc.getResult());
                                  });
    };
    addAndMakeVisible (dragZone);

    addChildComponent (setupPanel);
    addAndMakeVisible (nuleaLink);
    for (auto* t : { &tabHistory, &tabBpm, &tabVideo, &tabSettings }) addAndMakeVisible (t);
    tabVideo.onClick = [this] { showPage (videoPage.isVisible() ? nullptr : &videoPage); };
    tabHistory.onClick = [this] { showPage (historyPage.isVisible() ? nullptr : &historyPage); };
    tabBpm.onClick = [this] { showPage (bpmPage.isVisible() ? nullptr : &bpmPage); };
    tabSettings.onClick = [this] { showPage (settingsPage.isVisible() ? nullptr : &settingsPage); };
    for (auto* pg : std::initializer_list<Page*> { &historyPage, &bpmPage, &settingsPage, &videoPage })
    {
        addChildComponent (pg);
        pg->close.onClick = [this] { showPage (nullptr); };
    }
    historyPage.onLoaded = [this] { showPage (nullptr); };

    pitchOpen = engine.params.pitchSt != 0;
    setSize (560, 648);
    refreshControls();
    startTimerHz (30);

   #if HALO_DEV_HOOKS
    // headless screenshots, off in release builds
    auto testScale = juce::SystemStats::getEnvironmentVariable ("HALO_TEST_SCALE", {});
    if (testScale.isNotEmpty()) juce::Desktop::getInstance().setGlobalScaleFactor (testScale.getFloatValue());
    auto testFile = juce::SystemStats::getEnvironmentVariable ("HALO_TEST_FILE", {});
    if (testFile.isNotEmpty()) engine.loadLocalFile (juce::File (testFile));
    if (juce::SystemStats::getEnvironmentVariable ("HALO_TEST_SETUP", {}).isNotEmpty()) engine.downloadTools (true);
    auto testUrl = juce::SystemStats::getEnvironmentVariable ("HALO_TEST_URL", {});
    if (testUrl.isNotEmpty()) engine.fetchUrl (testUrl);
    auto testPage = juce::SystemStats::getEnvironmentVariable ("HALO_TEST_PAGE", {});
    auto testSel = juce::SystemStats::getEnvironmentVariable ("HALO_TEST_SEL", {});
    juce::Timer::callAfterDelay (1500, [this, testPage, testSel]
    {
        if (testSel.isNotEmpty())
        {
            engine.setSelection (0.3f, 0.55f);
            auto q = engine.params; q.speed = 0.85f; q.pitchSt = 2; q.fadeIn = true; engine.setParams (q, true);
            pitchOpen = true; resized(); refreshControls();
        }
        if (testPage == "history") showPage (&historyPage);
        if (testPage == "bpm") showPage (&bpmPage);
        if (testPage == "settings") showPage (&settingsPage);
        if (testPage == "video")
        {
            auto img = juce::SystemStats::getEnvironmentVariable ("HALO_TEST_IMG", {});
            if (img.isNotEmpty()) videoPage.setCover (juce::File (img));
            showPage (&videoPage);
        }
    });
   #endif
}

HaloEditor::~HaloEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void HaloEditor::showFlash (const juce::String& m, bool err)
{
    flash = m; flashIsError = err; flashUntil = juce::Time::getMillisecondCounter() + 4000;
    repaint();
}

void HaloEditor::setupSlider (juce::Slider& s, std::function<void (EditParams&, double)> apply, bool commitOnRelease)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    auto dragging = std::make_shared<bool> (false);
    auto commit = [this, &s, apply]
    {
        auto q = engine.params;
        apply (q, s.getValue());
        engine.setParams (q, false);
    };
    s.onDragStart = [this, dragging] { *dragging = true; engine.beginSliderGesture(); };
    s.onDragEnd = [this, dragging, commit] { *dragging = false; commit(); engine.endSliderGesture(); };
    s.onValueChange = [this, dragging, commit, commitOnRelease]
    {
        repaint();
        if (commitOnRelease && *dragging) return; // expensive: wait for release
        if (! *dragging) engine.beginSliderGesture();
        commit();
        if (! *dragging) engine.endSliderGesture();
    };
    s.updateText();
    addAndMakeVisible (s);
}

void HaloEditor::toggleParam (std::function<void (EditParams&)> fn)
{
    if (! engine.hasSample()) return;
    auto q = engine.params;
    fn (q);
    engine.setParams (q, true);
}

void HaloEditor::showPage (juce::Component* page)
{
    for (juce::Component* pg : { (juce::Component*) &historyPage, (juce::Component*) &bpmPage, (juce::Component*) &settingsPage, (juce::Component*) &videoPage })
        pg->setVisible (pg == page);
    if (page == &videoPage) videoPage.refresh();
    tabVideo.setToggleState (page == &videoPage, juce::dontSendNotification);
    if (page == &historyPage) historyPage.refresh();
    if (page == &settingsPage) settingsPage.refresh();
    if (page == &bpmPage) bpmPage.refresh();
    tabHistory.setToggleState (page == &historyPage, juce::dontSendNotification);
    tabBpm.setToggleState (page == &bpmPage, juce::dontSendNotification);
    tabSettings.setToggleState (page == &settingsPage, juce::dontSendNotification);
    if (page != nullptr) page->toFront (false);
    repaint();
}

void HaloEditor::refreshControls()
{
    const bool has = engine.hasSample();
    for (auto* c : std::initializer_list<juce::Component*> { &playBtn, &wave, &loopBtn, &trimBtn, &revBtn, &fadeInBtn, &fadeOutBtn,
                                                             &normBtn, &undoBtn, &volSlider, &speedSlider, &pitchBtn, &exportBtn, &folderBtn })
        c->setVisible (has);
    pitchSlider.setVisible (has && pitchOpen);
    const bool needSetup = ! engine.toolsReady();
    setupPanel.setVisible (needSetup);
    if (needSetup) { setupPanel.refresh(); setupPanel.toFront (false); }
    for (auto* pg : { (juce::Component*) &historyPage, (juce::Component*) &bpmPage, (juce::Component*) &settingsPage, (juce::Component*) &videoPage })
        if (pg->isVisible()) pg->toFront (false);
    if (videoPage.isVisible()) videoPage.refresh();

    for (int i = 0; i < 3; ++i) fmt[i].setToggleState (engine.exportFormat == i, juce::dontSendNotification);
    playBtn.setIcon (engine.playing.load() ? 2 : 1);
    loopBtn.setToggleState (engine.looping.load(), juce::dontSendNotification);
    revBtn.setToggleState (engine.params.reverse, juce::dontSendNotification);
    fadeInBtn.setToggleState (engine.params.fadeIn, juce::dontSendNotification);
    fadeOutBtn.setToggleState (engine.params.fadeOut, juce::dontSendNotification);
    normBtn.setToggleState (engine.params.normalize, juce::dontSendNotification);
    pitchBtn.setToggleState (pitchOpen, juce::dontSendNotification);
    trimBtn.setEnabled (engine.hasSelection());
    undoBtn.setEnabled (engine.canUndo());
    if (! volSlider.isMouseButtonDown())   volSlider.setValue (engine.params.volDb, juce::dontSendNotification);
    if (! speedSlider.isMouseButtonDown()) speedSlider.setValue (engine.params.speed, juce::dontSendNotification);
    if (! pitchSlider.isMouseButtonDown()) pitchSlider.setValue (engine.params.pitchSt, juce::dontSendNotification);
    goBtn.setButtonText (engine.isBusy() ? u8 ("\xc3\x97") : u8 ("\xe2\x86\x92"));
    if (historyPage.isVisible()) historyPage.refresh();
    if (bpmPage.isVisible()) bpmPage.refresh();
    if (settingsPage.isVisible()) settingsPage.refresh();
    repaint();
}

void HaloEditor::timerCallback()
{
    if (engine.changeCounter != lastCounter)
    {
        lastCounter = engine.changeCounter;
        if (engine.params.pitchSt != 0 && ! pitchOpen) { pitchOpen = true; resized(); }
        refreshControls();
    }
    if (linkBox.hasKeyboardFocus (true) != linkFocused) { linkFocused = ! linkFocused; repaint (linkFrame); }
    const bool playing = engine.playing.load();
    if (playing || wasPlaying)
    {
        wave.repaint();
        if (playing != wasPlaying) refreshControls();
    }
    wasPlaying = playing;

    if (++liveTick >= 60) // every 2 s
    {
        liveTick = 0;
        double sr = 0;
        auto audio = proc.copyLiveAudio (sr);
        if (! audio.empty()) engine.requestLiveAnalysis (std::move (audio), sr);
    }
    if (flashUntil != 0 && juce::Time::getMillisecondCounter() > flashUntil) { flashUntil = 0; repaint(); }
}

void HaloEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);

    // header: angels either side of the halo logo
    auto drawImg = [&] (const juce::Image& img, juce::Rectangle<float> area, bool alignRight)
    {
        if (! img.isValid()) return;
        const float h = area.getHeight();
        const float w = h * (float) img.getWidth() / (float) img.getHeight();
        auto dst = alignRight ? area.withLeft (area.getRight() - w) : area.withWidth (w);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (img, dst, juce::RectanglePlacement::stretchToFit);
    };
    drawImg (angelsLeft, { 12.0f, 8.0f, 230.0f, (float) headerArea.getHeight() - 8.0f }, false);
    drawImg (angelsRight, { (float) getWidth() - 242.0f, 10.0f, 230.0f, (float) headerArea.getHeight() - 10.0f }, true);

    const float cx = getWidth() * 0.5f;
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.drawEllipse (cx - 29, 26, 58, 16, 6.0f);
    g.setColour (col::text);
    g.drawEllipse (cx - 29, 26, 58, 16, 2.6f);
    g.setFont (mono (16.0f, true));
    g.drawText ("halosampler", juce::Rectangle<float> (cx - 90, 50, 180, 22), juce::Justification::centred);

    // link box frame + icon (the text editor itself sits right of the icon)
    {
        auto lf = linkFrame.toFloat().reduced (0.75f);
        g.setColour (col::field);
        g.fillRoundedRectangle (lf, 10.0f);
        g.setColour (linkBox.hasKeyboardFocus (true) ? col::text : col::border);
        g.drawRoundedRectangle (lf, 10.0f, 1.2f);
        const float x = lf.getX() + 14, y = lf.getCentreY();
        g.setColour (col::text);
        g.drawRoundedRectangle (x, y - 5.5f, 12, 8, 4, 1.6f);
        g.drawRoundedRectangle (x + 7, y - 1.5f, 12, 8, 4, 1.6f);
    }

    // status
    const bool showFlash = flashUntil != 0;
    g.setFont (mono (12.5f));
    g.setColour ((showFlash ? flashIsError : engine.statusIsError) ? col::error : col::text.withAlpha (0.85f));
    g.drawText (showFlash ? flash : engine.status, statusArea.withHeight (18), juce::Justification::centred, true);
    if (engine.progress >= 0.0f && ! showFlash)
    {
        auto bar = statusArea.withTrimmedTop (21).withHeight (4).reduced (70, 0).toFloat();
        g.setColour (col::softLine); g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (col::text); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, engine.progress)), 2.0f);
    }

    // card
    auto cardF = cardArea.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.05f));
    g.fillRoundedRectangle (cardF.translated (0, 2), 16.0f);
    g.setColour (col::card);
    g.fillRoundedRectangle (cardF, 16.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (cardF.reduced (0.6f), 16.0f, 1.2f);

    if (engine.hasSample())
    {
        const int x = playBtn.getRight() + 14;
        g.setColour (col::text);
        g.setFont (mono (15.0f, true));
        g.drawText (engine.title, x, playBtn.getY() - 1, cardArea.getRight() - x - 18, 19, juce::Justification::centredLeft, true);

        juce::StringArray info;
        info.add (fmtTime (engine.fullLengthSeconds(), true));
        if (engine.fileTempo.valid) info.add (fmtBpm (engine.displayTempo(), 0) + " bpm");
        if (engine.fileKey.valid()) info.add (engine.displayKey().shortName());
        info.add (engine.formatLabel());
        g.setColour (col::dim);
        g.setFont (mono (12.5f));
        g.drawText (info.joinIntoString (" / "), x, playBtn.getY() + 19, cardArea.getRight() - x - 18, 16, juce::Justification::centredLeft, true);

        auto wb = wave.getBounds();
        g.setColour (col::text);
        g.setFont (mono (12.0f));
        g.drawText ("0:00", wb.getX(), wb.getBottom() + 3, 60, 14, juce::Justification::centredLeft);
        g.drawText (fmtTime (engine.fullLengthSeconds()), wb.getRight() - 60, wb.getBottom() + 3, 60, 14, juce::Justification::centredRight);
        g.drawText (engine.hasSelection()
                        ? "selection " + fmtTime ((engine.selEnd - engine.selStart) * engine.fullLengthSeconds(), true) + "  (drag it out, dbl-click clears)"
                        : juce::String ("drag on the wave to select"),
                    wb.getX() + 60, wb.getBottom() + 3, wb.getWidth() - 120, 14, juce::Justification::centred);

        g.setColour (col::dim);
        g.setFont (mono (13.0f));
        g.drawText ("vol", volSlider.getX() - 36, volSlider.getY(), 34, volSlider.getHeight(), juce::Justification::centredLeft);
        g.drawText ("speed", speedSlider.getX() - 50, speedSlider.getY(), 48, speedSlider.getHeight(), juce::Justification::centredLeft);
        auto valueText = [&] (juce::Slider& sl)
        {
            g.setColour (col::text);
            g.setFont (mono (13.0f));
            g.drawText (sl.getTextFromValue (sl.getValue()), sl.getRight() + 4, sl.getY(), 60, sl.getHeight(), juce::Justification::centredLeft);
        };
        valueText (volSlider);
        valueText (speedSlider);
        g.setColour (col::dim);
        g.setFont (mono (13.0f));
        if (pitchOpen)
        {
            g.drawText ("pitch", pitchSlider.getX() - 50, pitchSlider.getY(), 48, pitchSlider.getHeight(), juce::Justification::centredLeft);
            valueText (pitchSlider);
        }
        else
        {
            g.setColour (col::faint);
            g.setFont (mono (11.5f));
            g.drawText ("speed keeps the key - tap pitch to change key", hintArea, juce::Justification::centredLeft, true);
        }
    }
    else
    {
        g.setColour (col::dim);
        g.setFont (mono (13.0f));
        g.drawFittedText ("nothing loaded yet\n\npaste a youtube / soundcloud link above\nor drop an audio file anywhere on here",
                          emptyArea, juce::Justification::centred, 5);
    }

    // footer
    auto f = footerArea;
    g.setFont (mono (12.5f));
    juce::String liveText;
    if (engine.liveHasSignal && engine.liveTempo.valid)
        liveText = "live " + fmtBpm (engine.liveTempo.bpm, 1) + " bpm  " + engine.liveKey.shortName();
    else if (engine.hasSample() && engine.fileTempo.valid)
        liveText = "file " + fmtBpm (engine.displayTempo(), 1) + " bpm  " + engine.displayKey().shortName();
    else
        liveText = "live -";
    g.setColour (col::text.withAlpha (0.85f));
    g.setFont (mono (11.5f));
    g.drawText (liveText, f.getX(), f.getY(), 148, f.getHeight(), juce::Justification::centredLeft, true);

    g.setColour (col::dim);
    g.setFont (mono (12.0f));
    g.drawText ("made by", f.getRight() - 106, f.getY(), 58, f.getHeight(), juce::Justification::centredRight);

}

void HaloEditor::paintOverChildren (juce::Graphics& g)
{
    if (dropHover)
    {
        g.setColour (col::bg.withAlpha (0.85f));
        g.fillAll();
        g.setColour (col::text);
        g.setFont (mono (16.0f, true));
        g.drawText ("drop to load", getLocalBounds(), juce::Justification::centred);
    }
}

void HaloEditor::resized()
{
    auto r = getLocalBounds().reduced (20, 0);
    headerArea = getLocalBounds().removeFromTop (92);
    r.removeFromTop (92);

    auto row1 = r.removeFromTop (40);
    goBtn.setBounds (row1.removeFromRight (56));
    row1.removeFromRight (10);
    linkFrame = row1;
    linkBox.setBounds (row1.reduced (2, 3).withTrimmedLeft (40).withTrimmedRight (10));
    r.removeFromTop (10);

    auto row2 = r.removeFromTop (30);
    pasteBtn.setBounds (row2.removeFromRight (90));
    for (auto& b : fmt) { b.setBounds (row2.removeFromLeft (84)); row2.removeFromLeft (8); }
    r.removeFromTop (8);

    statusArea = r.removeFromTop (28);
    r.removeFromTop (2);

    footerArea = getLocalBounds().reduced (22, 0).removeFromBottom (40);
    r.setBottom (footerArea.getY() - 4);
    cardArea = r;

    auto pageArea = getLocalBounds().reduced (14, 0).withTop (headerArea.getBottom() - 2).withBottom (footerArea.getY() - 2);
    historyPage.setBounds (pageArea);
    bpmPage.setBounds (pageArea);
    settingsPage.setBounds (pageArea);
    videoPage.setBounds (pageArea);

    nuleaLink.setBounds (footerArea.getRight() - 50, footerArea.getY() + 8, 50, footerArea.getHeight() - 16);
    auto tabs = footerArea.withTrimmedLeft (150).withTrimmedRight (108);
    const int tw = tabs.getWidth() / 4;
    tabHistory.setBounds (tabs.removeFromLeft (tw));
    tabBpm.setBounds (tabs.removeFromLeft (tw));
    tabVideo.setBounds (tabs.removeFromLeft (tw));
    tabSettings.setBounds (tabs);

    auto c = cardArea.reduced (16, 14);
    auto top = c.removeFromTop (36);
    playBtn.setBounds (top.removeFromLeft (38));
    c.removeFromTop (12);
    wave.setBounds (c.removeFromTop (104));
    c.removeFromTop (22);

    auto ctl = c.removeFromTop (30);
    juce::Component* pills[] = { &loopBtn, &trimBtn, &revBtn, &fadeInBtn, &fadeOutBtn, &normBtn, &undoBtn };
    const int widths[] = { 54, 54, 76, 74, 82, 92, 54 };
    int total = 0; for (auto w : widths) total += w;
    const int gap = juce::jmax (3, (ctl.getWidth() - total) / 6);
    for (int i = 0; i < 7; ++i) { pills[i]->setBounds (ctl.removeFromLeft (widths[i])); ctl.removeFromLeft (gap); }
    c.removeFromTop (12);

    auto sl = c.removeFromTop (28);
    pitchBtn.setBounds (sl.removeFromRight (72));
    sl.removeFromRight (12);
    auto volArea = sl.removeFromLeft (sl.getWidth() / 2);
    volSlider.setBounds (volArea.withTrimmedLeft (36).withTrimmedRight (72));
    speedSlider.setBounds (sl.withTrimmedLeft (50).withTrimmedRight (56));
    c.removeFromTop (10);

    auto row = c.removeFromTop (30);
    folderBtn.setBounds (row.removeFromRight (80));
    row.removeFromRight (8);
    exportBtn.setBounds (row.removeFromRight (80));
    row.removeFromRight (14);
    hintArea = row;
    pitchSlider.setBounds (row.withTrimmedLeft (50).withWidth (juce::jmin (row.getWidth() - 120, 170)));
    c.removeFromTop (14);

    dragZone.setBounds (c.withTrimmedBottom (juce::jmax (0, c.getHeight() - 80)));
    emptyArea = cardArea.reduced (20).withBottom (dragZone.getY() - 6);
    setupPanel.setBounds (cardArea);
}

bool HaloEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;mp3;aif;aiff;flac;ogg;png;jpg;jpeg;gif")) return true;
    return false;
}

void HaloEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    for (auto& f : files)
    {
        juce::File file (f);
        if (file.hasFileExtension ("png;jpg;jpeg;gif")) { videoPage.setCover (file); showPage (&videoPage); break; }
        if (file.hasFileExtension ("wav;mp3;aif;aiff;flac;ogg"))
        {
            if (videoPage.isVisible()) videoPage.setAudio (file);
            else engine.loadLocalFile (file);
            break;
        }
    }
    repaint();
}
