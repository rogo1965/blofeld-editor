#include "ArpStepPage.h"

using blofeld::ModelType;

namespace
{
    const char* const kRowNames[] = { "Step", "Accent", "Glide", "Timing", "Length" };
    const char* const kStepShort[] = { "Note", "Pause", "Prev", "First", "Last", "F+L", "Chord", "Rand" };
    constexpr float kLabelW = 70.0f;
    juce::String key (int step, int row)
    {
        const char* suffix[] = { "step", "accent", "glide", "timing", "length" };
        return "arp" + juce::String (step + 1).paddedLeft ('0', 2) + suffix[row];
    }
}

//==============================================================================
StepGrid::StepGrid (BlofeldEditorProcessor& p) : proc (p)
{
    auto& m = proc.model (ModelType::Single);
    for (int s = 0; s < 16; ++s)
        for (int r = 0; r < NumRows; ++r)
            defIndex[(size_t) s][(size_t) r] = m.indexOf (key (s, r));
    patternIndex = m.indexOf ("arpeggiatorpattern");
    patternLengthIndex = m.indexOf ("arpeggiatorpatternlength");
    setTooltip ("Step row: click to pick the step type.  Accent / Timing / Length: click or drag the bars "
                "(bottom = Rest / Random / Legato).  Glide: click to toggle (drag across to paint).");
}

int StepGrid::value (int step, Row r) const
{
    const int i = idx (step, r);
    return i >= 0 ? proc.getValue (ModelType::Single, i) : 0;
}

juce::Rectangle<float> StepGrid::rowArea (Row r) const
{
    auto b = getLocalBounds().toFloat().reduced (4);
    const float heights[] = { 0.16f, 0.26f, 0.10f, 0.24f, 0.24f };
    float y = b.getY();
    for (int i = 0; i < (int) r; ++i) y += b.getHeight() * heights[i];
    return { b.getX(), y, b.getWidth(), b.getHeight() * heights[(int) r] };
}

juce::Rectangle<float> StepGrid::cell (int step, Row r) const
{
    auto a = rowArea (r);
    a.removeFromLeft (kLabelW);
    const float w = a.getWidth() / 16.0f;
    return juce::Rectangle<float> (a.getX() + step * w, a.getY(), w, a.getHeight()).reduced (2, 3);
}

void StepGrid::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff17191c));
    const auto accent = accentColour();
    const int len = patternLengthIndex >= 0 ? proc.getValue (ModelType::Single, patternLengthIndex) + 1 : 16;
    const int pattern = patternIndex >= 0 ? proc.getValue (ModelType::Single, patternIndex) : 1;

    for (int r = 0; r < NumRows; ++r)
    {
        auto a = rowArea ((Row) r);
        g.setColour (juce::Colours::grey);
        g.setFont (uiFont (12.0f, true));
        g.drawText (kRowNames[r], a.removeFromLeft (kLabelW).toNearestInt(), juce::Justification::centredLeft);
    }

    for (int s = 0; s < 16; ++s)
    {
        const bool active = s < len;
        const float alpha = active ? 1.0f : 0.3f;
        // step number on top of the step row
        // step type
        {
            auto c = cell (s, StepType);
            const int v = value (s, StepType);
            g.setColour ((v == 1 ? juce::Colour (0xff3a2a2a) : juce::Colour (0xff2c3035)).withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (c, 3.0f);
            g.setColour (juce::Colours::white.withAlpha (alpha));
            g.setFont (uiFont (11.0f));
            g.drawText (juce::String (s + 1), c.removeFromTop (c.getHeight() * 0.45f).toNearestInt(), juce::Justification::centred);
            g.setColour ((v == 0 ? accent : juce::Colours::orange).withAlpha (alpha));
            g.drawText (kStepShort[juce::jlimit (0, 7, v)], c.toNearestInt(), juce::Justification::centred);
        }
        // bars
        for (Row r : { Accent, Timing, Length })
        {
            auto c = cell (s, r);
            const int v = value (s, r);
            g.setColour (juce::Colour (0xff23262b));
            g.fillRect (c);
            g.setColour (juce::Colour (0xff3a3f46));
            g.drawHorizontalLine ((int) (c.getBottom() - c.getHeight() * 4.0f / 7.0f), c.getX(), c.getRight());   // "0" line
            if (v == 0)
            {
                g.setColour (juce::Colours::orange.withAlpha (alpha));
                g.setFont (uiFont (10.0f));
                g.drawText (r == Accent ? "Rest" : r == Timing ? "Rand" : "Leg.", c.toNearestInt(), juce::Justification::centredBottom);
            }
            else
            {
                const float h = c.getHeight() * (float) v / 7.0f;
                g.setColour (accent.withAlpha (0.35f + 0.6f * alpha));
                g.fillRect (c.withTop (c.getBottom() - h));
            }
        }
        // glide
        {
            auto c = cell (s, Glide);
            const bool on = value (s, Glide) != 0;
            g.setColour (on ? accent.withAlpha (alpha) : juce::Colour (0xff2c3035));
            g.fillRoundedRectangle (c.reduced (c.getWidth() * 0.2f, 1.0f), 3.0f);
        }
    }

    if (pattern != 1)
    {
        g.setColour (juce::Colours::orange);
        g.setFont (uiFont (12.0f));
        g.drawText (pattern == 0 ? "Arp pattern is Off - press \"Use this pattern\" to hear these steps"
                                 : "The arp plays preset pattern " + juce::String (pattern - 1) + " - press \"Use this pattern\" to play these steps",
                    getLocalBounds().removeFromBottom (16), juce::Justification::centredRight);
    }
}

void StepGrid::setFromMouse (juce::Point<float> p, bool first, const juce::ModifierKeys& mods)
{
    for (int r = 0; r < NumRows; ++r)
    {
        if (first && ! rowArea ((Row) r).contains (p)) continue;
        if (! first && r != dragRow) continue;
        for (int s = 0; s < 16; ++s)
        {
            auto c = cell (s, (Row) r).expanded (2, first ? 3 : 1000);
            if (! c.contains (p)) continue;
            const int i = idx (s, (Row) r);
            if (i < 0) return;
            auto begin = [this, i] { if (std::find_if (gestures.begin(), gestures.end(), [i] (auto& g) { return g.second == i; }) == gestures.end())
                                         { proc.beginGesture (ModelType::Single, i); gestures.push_back ({ 0, i }); } };
            if (r == StepType)
            {
                if (! first) return;
                juce::PopupMenu m;
                for (int k = 0; k < 8; ++k)
                    m.addItem (k + 1, blofeld::BlofeldModel::display (proc.model (ModelType::Single).defs[i], k), true, value (s, StepType) == k);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cell (s, StepType).toNearestInt())),
                    [this, i] (int res) { if (res > 0) { proc.beginGesture (ModelType::Single, i); proc.setValue (ModelType::Single, i, res - 1);
                                                         proc.endGesture (ModelType::Single, i); repaint(); } });
                return;
            }
            dragRow = r;
            if (r == Glide)
            {
                if (first) glideTarget = value (s, Glide) ? 0 : 1;
                begin();
                proc.setValue (ModelType::Single, i, glideTarget);
            }
            else
            {
                auto cc = cell (s, (Row) r);
                int v = juce::jlimit (0, 7, (int) std::ceil ((cc.getBottom() - p.y) / cc.getHeight() * 7.0f));
                if (mods.isPopupMenu() || mods.isAltDown()) v = 4;   // right-click / alt = centre (0)
                begin();
                proc.setValue (ModelType::Single, i, v);
            }
            repaint();
            return;
        }
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e) { dragRow = -1; setFromMouse (e.position, true, e.mods); }
void StepGrid::mouseDrag (const juce::MouseEvent& e) { if (dragRow > 0) setFromMouse (e.position, false, e.mods); }
void StepGrid::mouseUp (const juce::MouseEvent&)
{
    for (auto& g : gestures) proc.endGesture (ModelType::Single, g.second);
    gestures.clear();
    dragRow = -1;
}

//==============================================================================
ArpStepPage::ArpStepPage (BlofeldEditorProcessor& p) : proc (p), grid (p)
{
    // the regular arpeggiator settings as knobs on top
    auto box = std::make_unique<SectionBox> ("Arpeggiator");
    auto& m = proc.model (ModelType::Single);
    for (int i = 0; i < m.numDefs; ++i)
        if (juce::String (m.defs[i].tab) == "Arp")
            box->add (std::make_unique<ParamControl> (proc, ModelType::Single, i));
    settings.addSection (std::move (box));
    addAndMakeVisible (settings);
    addAndMakeVisible (grid);

    for (auto* b : { &useUserButton, &resetButton, &randomButton }) addAndMakeVisible (b);
    useUserButton.setTooltip ("Set Pattern = User and switch the arpeggiator on");
    useUserButton.onClick = [this]
    {
        auto& mm = proc.model (ModelType::Single);
        for (auto [k, v] : std::initializer_list<std::pair<const char*, int>> { { "arpeggiatorpattern", 1 }, { "arpeggiatormode", 1 } })
        {
            const int i = mm.indexOf (k);
            if (i >= 0 && ! (juce::String (k) == "arpeggiatormode" && proc.getValue (ModelType::Single, i) != 0))
                { proc.beginGesture (ModelType::Single, i); proc.setValue (ModelType::Single, i, v); proc.endGesture (ModelType::Single, i); }
        }
        refresh();
    };
    resetButton.onClick = [this]
    {
        setAll (StepGrid::StepType, 0); setAll (StepGrid::Accent, 4); setAll (StepGrid::Glide, 0);
        setAll (StepGrid::Timing, 4); setAll (StepGrid::Length, 4);
    };
    randomButton.setTooltip ("Random accents, rests and glides - a quick way to get ideas");
    randomButton.onClick = [this]
    {
        auto& r = juce::Random::getSystemRandom();
        auto& mm = proc.model (ModelType::Single);
        for (int s = 0; s < 16; ++s)
        {
            auto set = [&] (const char* suffix, int v)
            {
                const int i = mm.indexOf ("arp" + juce::String (s + 1).paddedLeft ('0', 2) + suffix);
                if (i >= 0) { proc.beginGesture (ModelType::Single, i); proc.setValue (ModelType::Single, i, v); proc.endGesture (ModelType::Single, i); }
            };
            const int roll = r.nextInt (10);
            set ("step", roll == 0 ? 1 : roll == 1 ? 6 : 0);
            set ("accent", 2 + r.nextInt (6));
            set ("glide", r.nextInt (6) == 0 ? 1 : 0);
            set ("length", 2 + r.nextInt (5));
            set ("timing", 4);
        }
        refresh();
    };

    help.setFont (uiFont (11.5f));
    help.setColour (juce::Label::textColourId, juce::Colours::grey);
    help.setText ("The user pattern plays when Pattern = User. Pattern Length sets how many steps loop (greyed steps are skipped). "
                  "Step types: Note, Pause, Previous, First, Last, First+Last, Chord, Random. Accent scales velocity, "
                  "Timing shifts the step (bottom = random), Length sets the note length (bottom = legato). "
                  "Right-click a bar to reset it to the middle.", juce::dontSendNotification);
    help.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (help);
}

void ArpStepPage::setAll (StepGrid::Row row, int v)
{
    const char* suffix[] = { "step", "accent", "glide", "timing", "length" };
    auto& m = proc.model (ModelType::Single);
    for (int s = 0; s < 16; ++s)
    {
        const int i = m.indexOf ("arp" + juce::String (s + 1).paddedLeft ('0', 2) + suffix[(int) row]);
        if (i >= 0) { proc.beginGesture (ModelType::Single, i); proc.setValue (ModelType::Single, i, v); proc.endGesture (ModelType::Single, i); }
    }
    refresh();
}

void ArpStepPage::refresh()
{
    settings.refresh();
    grid.refresh();
}

void ArpStepPage::paint (juce::Graphics& g) { g.fillAll (juce::Colour (0xff26292d)); }

void ArpStepPage::resized()
{
    auto r = getLocalBounds().reduced (6);
    const int h = settings.layoutForWidth (r.getWidth());
    settings.setBounds (r.removeFromTop (h));
    auto row = r.removeFromTop (30);
    useUserButton.setBounds (row.removeFromLeft (140).reduced (2));
    resetButton.setBounds (row.removeFromLeft (110).reduced (2));
    randomButton.setBounds (row.removeFromLeft (110).reduced (2));
    help.setBounds (r.removeFromBottom (36));
    grid.setBounds (r.reduced (0, 4));
}
