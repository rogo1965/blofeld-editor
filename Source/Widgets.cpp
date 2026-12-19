#include "Widgets.h"

using blofeld::ModelType;
using blofeld::Kind;

namespace
{
    const juce::Colour kBg     { 0xff1d1f22 };
    const juce::Colour kPanel  { 0xff26292d };
    const juce::Colour kBox    { 0xff2c3035 };
    const juce::Colour kAccent { 0xff4fb3d1 };   // Blofeld blue
    constexpr int kCellW = 80, kCellH = 96;

    juce::Font makeFont (float size, bool bold = false)
    {
       #if JUCE_MAJOR_VERSION >= 8
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
       #else
        return juce::Font (size, bold ? juce::Font::bold : juce::Font::plain);
       #endif
    }

    const char* const kDriveCurves[] = { "Clipping", "Tube", "Hard", "Medium", "Soft", "Pickup 1", "Pickup 2", "Rectifier", "Square", "Binary", "Overflow", "Sine Shaper", "Osc 1 Mod" };
    const char* const kClockLengths[] = { "1/96", "1/48", "1/32", "1/16 T", "1/32 .", "1/16", "1/8T", "1/16 .", "1/8", "1/4 T", "1/8 .", "1/4", "1/2 T", "1/4 .", "1/2", "1/1 T", "1/2 .", "1", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "8", "9", "10" };
}

juce::Colour accentColour() { return kAccent; }
juce::Font uiFont (float size, bool bold) { return makeFont (size, bold); }

//==============================================================================
ParamControl::ParamControl (BlofeldEditorProcessor& p, ModelType t, int i)
    : proc (p), type (t), index (i), def (p.model (t).defs[i])
{
    name.setText (def.label, juce::dontSendNotification);
    {
        const juce::String key (def.key);
        if (key.startsWith ("effect") && key.contains ("parameter"))
        {
            fxParam = key.fromFirstOccurrenceOf ("parameter", false, false).getIntValue();
            fxTypeIndex = p.model (t).indexOf ("effect" + key.substring (6, 7) + "type");
        }
    }
    name.setJustificationType (juce::Justification::centred);
    name.setFont (makeFont (11.5f));
    name.setMinimumHorizontalScale (0.7f);
    addAndMakeVisible (name);

    if (def.kind == Kind::Choice)
    {
        for (int k = 0; k < def.numChoices; ++k)
            combo.addItem (juce::String (def.choices[k]).trim() + (def.numChoices > 40 ? " (" + juce::String (k) + ")" : ""), k + 1);
        combo.onChange = [this]
        {
            if (! updating && combo.getSelectedId() > 0)
            {
                proc.beginGesture (type, index);
                proc.setValue (type, index, combo.getSelectedId() - 1);
                proc.endGesture (type, index);
            }
        };
        addAndMakeVisible (combo);
    }
    else if (def.kind == Kind::Bool)
    {
        toggle.setButtonText ({});
        toggle.onClick = [this]
        {
            if (updating) return;
            proc.beginGesture (type, index);
            proc.setValue (type, index, toggle.getToggleState() ? 1 : 0);
            proc.endGesture (type, index);
        };
        addAndMakeVisible (toggle);
    }
    else
    {
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, kCellW - 8, 18);
        knob.setRange (def.min, def.max, 1);
        knob.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
        knob.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff4a4f57));
        knob.setColour (juce::Slider::thumbColourId, juce::Colours::white);
        knob.setDoubleClickReturnValue (true, p.model (t).defaultValue (i));
        const auto* d = &def;
        knob.textFromValueFunction = [d, this] (double v)
        {
            const int iv = juce::roundToInt (v);
            if (fxParam >= 0)
            {
                if (fxLabel == "Curve")         return juce::String (kDriveCurves[juce::jlimit (0, 12, iv)]);
                if (fxLabel == "Neg. Polarity") return juce::String (iv ? "On" : "Off");
                if (fxLabel == "Length" && fxType == 7) return juce::String (kClockLengths[iv > 29 ? 0 : iv]);
                if (fxLabel == "Spread") return juce::String (iv - 64);
                return juce::String (iv);
            }
            return blofeld::BlofeldModel::display (*d, iv);
        };
        knob.valueFromTextFunction = [d] (const juce::String& s) { return (double) (s.getIntValue() + d->offset); };
        knob.updateText();
        knob.onDragStart  = [this] { proc.beginGesture (type, index); };
        knob.onDragEnd    = [this] { proc.endGesture (type, index); };
        knob.onValueChange = [this] { if (! updating) proc.setValue (type, index, (int) knob.getValue()); };
        addAndMakeVisible (knob);
    }
    refresh();
}

int ParamControl::cellsWide() const { return def.kind == Kind::Choice ? 2 : 1; }

bool ParamControl::refresh()
{
    bool layoutChanged = false;
    if (fxParam >= 0 && fxTypeIndex >= 0)
    {
        const int t = proc.getValue (type, fxTypeIndex);
        if (t != fxType)
        {
            fxType = t;
            fxLabel = blofeld::effectParamLabel (t, fxParam);
            name.setText (fxLabel, juce::dontSendNotification);
            const bool vis = fxLabel.isNotEmpty();
            if (vis != shouldShow) { shouldShow = vis; setVisible (vis); layoutChanged = true; }
            knob.updateText();
        }
    }
    const int v = proc.getValue (type, index);
    if (v == shown) return layoutChanged;
    shown = v;
    const juce::ScopedValueSetter<bool> svs (updating, true);
    if (def.kind == Kind::Choice)      combo.setSelectedId (v + 1, juce::dontSendNotification);
    else if (def.kind == Kind::Bool)   toggle.setToggleState (v != 0, juce::dontSendNotification);
    else if (! knob.isMouseButtonDown()) knob.setValue (v, juce::dontSendNotification);
    return layoutChanged;
}

void ParamControl::resized()
{
    auto r = getLocalBounds().reduced (3);
    name.setBounds (r.removeFromTop (16));
    if (def.kind == Kind::Choice)    combo.setBounds (r.withSizeKeepingCentre (r.getWidth(), 24));
    else if (def.kind == Kind::Bool) toggle.setBounds (r.withSizeKeepingCentre (26, 26));
    else                             knob.setBounds (r);
}

//==============================================================================
SectionBox::SectionBox (const juce::String& t) : title (t) { setName (t); }

void SectionBox::add (std::unique_ptr<ParamControl> c)
{
    addChildComponent (*c);
    c->setVisible (c->shouldShow);
    controls.push_back (std::move (c));
}

juce::Point<int> SectionBox::layoutFor (int maxWidth)
{
    int totalCells = 0;
    for (auto& c : controls) if (c->shouldShow) totalCells += c->cellsWide();
    totalCells = juce::jmax (1, totalCells);
    const int maxCells = juce::jmax (2, (maxWidth - 12) / kCellW);
    const int rowCells = juce::jmin (totalCells, maxCells);

    int x = 0, y = 0;
    for (auto& c : controls)
    {
        if (! c->shouldShow) continue;
        const int w = c->cellsWide();
        if (x + w > rowCells) { x = 0; ++y; }
        c->setBounds (6 + x * kCellW, 22 + y * kCellH, w * kCellW, kCellH);
        x += w;
    }
    const int width = juce::jmax (rowCells * kCellW + 12, 120);
    return { width, 22 + (y + 1) * kCellH + 6 };
}

void SectionBox::paint (juce::Graphics& g)
{
    g.setColour (kBox);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    g.setColour (kAccent);
    g.setFont (makeFont (13.0f, true));
    g.drawText (title, 8, 3, getWidth() - 16, 16, juce::Justification::centredLeft);
}

//==============================================================================
void PageComponent::addSection (std::unique_ptr<SectionBox> s)
{
    addAndMakeVisible (*s);
    sections.push_back (std::move (s));
}

int PageComponent::layoutForWidth (int width)
{
    int x = 6, y = 6, rowH = 0;
    for (auto& s : sections)
    {
        auto size = s->layoutFor (width - 12);
        if (x > 6 && x + size.x > width - 6) { x = 6; y += rowH + 6; rowH = 0; }
        s->setBounds (x, y, size.x, size.y);
        x += size.x + 6;
        rowH = juce::jmax (rowH, size.y);
    }
    const int h = y + rowH + 6;
    setSize (width, h);
    return h;
}

void PageComponent::refresh()
{
    bool relayout = false;
    for (auto& s : sections)
        for (auto& c : s->controls) relayout |= c->refresh();
    if (relayout && getWidth() > 0) layoutForWidth (getWidth());
}

//==============================================================================
PlayerPanel::PlayerPanel (BlofeldEditorProcessor& p)
    : proc (p), keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    for (auto* s : { &pitchWheel, &modWheel })
    {
        s->setSliderStyle (juce::Slider::LinearBarVertical);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setColour (juce::Slider::trackColourId, kAccent.withAlpha (0.6f));
        addAndMakeVisible (s);
    }
    pitchWheel.setRange (-8192, 8191, 1);
    pitchWheel.setValue (0, juce::dontSendNotification);
    pitchWheel.onValueChange = [this] { proc.sendToBlofeld (juce::MidiMessage::pitchWheel (1, (int) pitchWheel.getValue() + 8192)); };
    pitchWheel.onDragEnd = [this] { pitchWheel.setValue (0); };
    modWheel.setRange (0, 127, 1);
    modWheel.onValueChange = [this] { proc.sendToBlofeld (juce::MidiMessage::controllerEvent (1, 1, (int) modWheel.getValue())); };

    velocitySlider.setSliderStyle (juce::Slider::LinearHorizontal);
    velocitySlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 36, 20);
    velocitySlider.setRange (1, 127, 1);
    velocitySlider.setValue (proc.velocity.load(), juce::dontSendNotification);
    velocitySlider.onValueChange = [this] { proc.velocity = (int) velocitySlider.getValue(); };
    addAndMakeVisible (velocitySlider);

    for (auto* l : { &pitchLabel, &modLabel, &velLabel, &octLabel })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setFont (makeFont (12.0f));
        addAndMakeVisible (l);
    }
    octDown.onClick = [this] { setOctave (octave - 1); };
    octUp.onClick   = [this] { setOctave (octave + 1); };
    panic.onClick   = [this] { proc.allNotesOff(); };
    addAndMakeVisible (octDown);
    addAndMakeVisible (octUp);
    addAndMakeVisible (panic);

    keyboard.setKeyWidth (22.0f);
    keyboard.setAvailableRange (24, 108);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, kAccent);
    keyboard.setWantsKeyboardFocus (true);
    addAndMakeVisible (keyboard);
    setOctave (octave);
}

void PlayerPanel::setOctave (int o)
{
    octave = juce::jlimit (1, 7, o);
    keyboard.setLowestVisibleKey (octave * 12 + 12);
    keyboard.setKeyPressBaseOctave (octave + 1);
    octLabel.setText ("C" + juce::String (octave - 1), juce::dontSendNotification); // Ableton naming (C3 = 60)
}

void PlayerPanel::paint (juce::Graphics& g)
{
    g.setColour (kPanel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
}

void PlayerPanel::resized()
{
    auto r = getLocalBounds().reduced (8);
    auto wheels = r.removeFromLeft (80);
    auto labels = wheels.removeFromBottom (16);
    pitchLabel.setBounds (labels.removeFromLeft (40));
    modLabel.setBounds (labels);
    pitchWheel.setBounds (wheels.removeFromLeft (40).reduced (6, 0));
    modWheel.setBounds (wheels.reduced (6, 0));
    r.removeFromLeft (8);
    auto controls = r.removeFromLeft (150);
    velLabel.setBounds (controls.removeFromTop (16));
    velocitySlider.setBounds (controls.removeFromTop (24));
    controls.removeFromTop (6);
    auto octRow = controls.removeFromTop (26);
    octDown.setBounds (octRow.removeFromLeft (50));
    octUp.setBounds (octRow.removeFromRight (50));
    octLabel.setBounds (octRow);
    controls.removeFromTop (6);
    panic.setBounds (controls.removeFromTop (26));
    r.removeFromLeft (8);
    keyboard.setKeyWidth (juce::jmax (16.0f, (float) r.getWidth() / 49.0f)); // 49 white keys in C1..C8
    keyboard.setBounds (r);
}
