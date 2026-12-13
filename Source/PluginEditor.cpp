#include "PluginEditor.h"

namespace
{
    constexpr int editorW = 980, editorH = 640, margin = 18;
    constexpr int headerY = 12, headerH = 52;
    constexpr int sourceY = 74, sourceH = 22;
    constexpr int waveY = 102, waveH = 150;
    constexpr int buttonsY = 266, buttonsH = 68;
    constexpr int controlsY = 348, footerH = 30;
    constexpr int gap = 10;

    juce::Colour accentFor (BackVoxProcessor::Mode m)
    {
        return m == BackVoxProcessor::Mode::backverb ? ui::colours::backverb : ui::colours::stutter;
    }

    juce::String formatBeats (double beats)
    {
        if (beats >= 4.0 && std::abs (beats / 4.0 - std::round (beats / 4.0)) < 1.0e-3)
            return juce::String (juce::roundToInt (beats / 4.0)) + (beats > 4.0 ? " bars" : " bar");
        return juce::String (beats, 2) + " beats";
    }
}

namespace ui
{

juce::Font font (float height, bool bold, float kerning)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor (kerning);
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::backgroundColourId, colours::knobBody);
    setColour (juce::ComboBox::outlineColourId, colours::panelBorder);
    setColour (juce::TextEditor::backgroundColourId, colours::knobBody);
    setColour (juce::TextEditor::textColourId, colours::text);
    setColour (juce::TextEditor::outlineColourId, colours::panelBorder);
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::TextButton::buttonColourId, colours::knobBody);
    setAccent (colours::backverb);
}

void LookAndFeel::setAccent (juce::Colour c)
{
    accent = c;
    setColour (juce::PopupMenu::highlightedBackgroundColourId, c.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, colours::text);
    setColour (juce::ComboBox::arrowColourId, c);
    setColour (juce::TextEditor::focusedOutlineColourId, c);
    setColour (juce::TextEditor::highlightColourId, c.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, c);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& colour, bool highlighted, bool down)
{
    const auto b = button.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = colour.brighter (highlighted ? 0.1f : 0.0f);
    if (down) fill = fill.darker (0.2f);
    g.setColour (fill);
    g.fillRoundedRectangle (b, 7.0f);
    g.setColour (colours::panelBorder.brighter (0.2f));
    g.drawRoundedRectangle (b, 7.0f, 1.0f);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, juce::Slider& slider)
{
    const bool big = slider.getName() == "big";
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float arcWidth = big ? 5.0f : 3.5f;
    const float arcRadius = radius - arcWidth * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::track);
    g.strokePath (track, juce::PathStrokeType (arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
    g.setColour (slider.isEnabled() ? accent : accent.withAlpha (0.3f));
    g.strokePath (value, juce::PathStrokeType (arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float bodyRadius = radius - arcWidth - (big ? 7.0f : 5.0f);
    const auto body = juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff22222d), body.getX(), body.getY(),
                                             colours::knobBody, body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawEllipse (body.reduced (0.5f), 1.0f);

    const auto tip = centre.getPointOnCircumference (bodyRadius * 0.82f, angle);
    const auto tail = centre.getPointOnCircumference (bodyRadius * 0.25f, angle);
    g.setColour (colours::text);
    g.drawLine ({ tail, tip }, big ? 3.5f : 2.5f);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool highlighted, bool)
{
    const auto area = button.getLocalBounds().toFloat();
    const float h = juce::jmin (area.getHeight(), 20.0f);
    const auto pill = juce::Rectangle<float> (juce::jmin (area.getWidth(), 40.0f), h).withCentre (area.getCentre());
    const bool on = button.getToggleState();

    g.setColour (on ? accent : colours::track.brighter (highlighted ? 0.15f : 0.0f));
    g.fillRoundedRectangle (pill, h * 0.5f);

    const float d = h - 6.0f;
    const auto thumb = juce::Rectangle<float> (d, d).withCentre ({ on ? pill.getRight() - h * 0.5f : pill.getX() + h * 0.5f,
                                                                   pill.getCentreY() });
    g.setColour (on ? colours::background : colours::textDim);
    g.fillEllipse (thumb);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box)
{
    const auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
    g.setColour (colours::knobBody);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (down || box.isMouseOver() ? accent.withAlpha (0.7f) : colours::panelBorder.brighter (0.2f));
    g.drawRoundedRectangle (b, 6.0f, 1.2f);

    const float cx = (float) w - 15.0f, cy = (float) h * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
    chevron.lineTo (cx, cy + 2.5f);
    chevron.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (accent);
    g.strokePath (chevron, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centred);
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (colours::panel);
    g.setColour (colours::panelBorder);
    g.drawRect (0, 0, w, h);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& n, bool isBig)
    : parameter (state.getParameter (paramId)), name (n), big (isBig)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
    slider.setName (big ? "big" : "");
    slider.setMouseDragSensitivity (big ? 320 : 220);
    slider.setVelocityBasedMode (false);
    addAndMakeVisible (slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
    slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
}

void Knob::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop (big ? 20 : 18);
    b.removeFromBottom (big ? 22 : 18);
    const int size = juce::jmin (b.getWidth(), b.getHeight(), big ? 150 : 68);
    slider.setBounds (b.withSizeKeepingCentre (size, size));
}

void Knob::paint (juce::Graphics& g)
{
    auto b = getLocalBounds();
    g.setColour (colours::text);
    g.setFont (font (big ? 13.0f : 11.5f, true, 0.12f));
    g.drawText (name, b.removeFromTop (big ? 20 : 18), juce::Justification::centred);

    g.setColour (colours::textDim);
    g.setFont (font (big ? 14.0f : 12.0f));
    g.drawText (parameter->getCurrentValueAsText(), b.removeFromBottom (big ? 22 : 18), juce::Justification::centred);
}

//==============================================================================
Choice::Choice (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& n)
    : name (n)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId)))
        box.addItemList (choice->choices, 1);

    addAndMakeVisible (box);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramId, box);
}

void Choice::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop (18);
    box.setBounds (b.withSizeKeepingCentre (juce::jmin (b.getWidth(), 120), 32).translated (0, -8));
}

void Choice::paint (juce::Graphics& g)
{
    g.setColour (colours::text);
    g.setFont (font (11.5f, true, 0.12f));
    g.drawText (name, getLocalBounds().removeFromTop (18), juce::Justification::centred);
}

//==============================================================================
Switch::Switch (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& c)
    : caption (c)
{
    addAndMakeVisible (button);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, paramId, button);
}

void Switch::resized()
{
    auto b = getLocalBounds();
    if (caption.isNotEmpty())
    {
        b.removeFromTop (18);
        button.setBounds (b.withSizeKeepingCentre (44, 24).translated (0, -8));
    }
    else
    {
        button.setBounds (b);
    }
}

void Switch::paint (juce::Graphics& g)
{
    if (caption.isEmpty())
        return;

    g.setColour (colours::text);
    g.setFont (font (11.5f, true, 0.12f));
    g.drawText (caption, getLocalBounds().removeFromTop (18), juce::Justification::centred);
}

//==============================================================================
ActionButton::ActionButton (const juce::String& l, const juce::String& s, Icon i)
    : juce::Button (l), label (l), subtitle (s), icon (i)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ActionButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto area = getLocalBounds().toFloat();
    auto face = area.removeFromTop (48.0f).reduced (1.0f);
    const auto* lnf = dynamic_cast<LookAndFeel*> (&getLookAndFeel());
    const auto accent = lnf != nullptr ? lnf->accent : colours::backverb;
    const float alpha = isEnabled() ? 1.0f : 0.4f;
    const bool lit = active && ! (blinking && (juce::Time::getMillisecondCounter() / 450) % 2 == 0);

    auto fill = primary ? colours::panel.interpolatedWith (accent, 0.16f) : juce::Colour (0xff121219);
    if (lit)
        fill = colours::panel.interpolatedWith (activeColour, 0.28f);
    if (highlighted && isEnabled())
        fill = fill.brighter (0.08f);
    if (down)
        fill = fill.darker (0.15f);

    g.setColour (fill.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (face, 9.0f);
    g.setColour ((lit ? activeColour : primary ? accent.withAlpha (0.35f) : colours::panelBorder).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (face, 9.0f, 1.2f);

    const auto textFont = font (15.0f, true, 0.12f);
    const float textW = juce::GlyphArrangement::getStringWidth (textFont, label);
    const float iconSize = 14.0f;
    const float contentW = iconSize + 10.0f + textW;
    const float x0 = face.getCentreX() - contentW * 0.5f;
    const auto iconBox = juce::Rectangle<float> (x0, face.getCentreY() - iconSize * 0.5f, iconSize, iconSize);
    const auto ink = ((primary || lit) ? colours::text : colours::textDim.brighter (highlighted ? 0.4f : 0.0f)).withMultipliedAlpha (alpha);

    g.setColour (icon == Icon::record && lit ? activeColour : ink);
    switch (icon)
    {
        case Icon::record:
            g.fillEllipse (iconBox.reduced (1.5f));
            break;

        case Icon::play:
        {
            juce::Path p;
            p.addTriangle (iconBox.getX() + 1.0f, iconBox.getY(), iconBox.getX() + 1.0f, iconBox.getBottom(),
                           iconBox.getRight(), iconBox.getCentreY());
            if (lit)
                g.fillRect (iconBox.reduced (1.5f));
            else
                g.fillPath (p);
            break;
        }

        case Icon::speaker:
        {
            const float heights[] = { 0.4f, 0.9f, 0.6f, 1.0f, 0.5f };
            for (int i = 0; i < 5; ++i)
            {
                const float bh = iconBox.getHeight() * heights[i];
                g.fillRoundedRectangle (iconBox.getX() + (float) i * 3.0f, iconBox.getCentreY() - bh * 0.5f, 1.8f, bh, 0.9f);
            }
            break;
        }

        case Icon::download:
        {
            juce::Path p;
            const float cx = iconBox.getCentreX();
            p.startNewSubPath (cx, iconBox.getY() - 1.0f);
            p.lineTo (cx, iconBox.getBottom() - 5.0f);
            p.startNewSubPath (cx - 4.5f, iconBox.getBottom() - 9.5f);
            p.lineTo (cx, iconBox.getBottom() - 5.0f);
            p.lineTo (cx + 4.5f, iconBox.getBottom() - 9.5f);
            p.startNewSubPath (iconBox.getX(), iconBox.getBottom() + 1.0f);
            p.lineTo (iconBox.getRight(), iconBox.getBottom() + 1.0f);
            g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            break;
        }
    }

    g.setColour (ink);
    g.setFont (textFont);
    g.drawText (label, juce::Rectangle<float> (iconBox.getRight() + 10.0f, face.getY(), textW + 4.0f, face.getHeight()),
                juce::Justification::centredLeft);

    g.setColour (colours::textDim.withMultipliedAlpha (alpha));
    g.setFont (font (12.0f));
    g.drawText (subtitle, area, juce::Justification::centred);
}

//==============================================================================
DragButton::DragButton()
    : ActionButton ("DRAG TO DAW", "Drag WAV to your project", Icon::download)
{
    primary = true;
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void DragButton::mouseDown (const juce::MouseEvent& e)
{
    dragStarted = false;
    ActionButton::mouseDown (e);
}

void DragButton::mouseDrag (const juce::MouseEvent& e)
{
    ActionButton::mouseDrag (e);

    if (dragStarted || e.getDistanceFromDragStart() < 6 || ! isEnabled() || createFile == nullptr)
        return;

    dragStarted = true;
    const auto file = createFile();
    if (! file.existsAsFile())
        return;

    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    if (onDragStarted != nullptr)
        onDragStarted (file);
}

//==============================================================================
ModeSwitch::ModeSwitch (BackVoxProcessor& p) : vox (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ModeSwitch::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (colours::knobBody);
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);

    const auto current = vox.getMode();
    const char* names[] = { "BACKVERB", "STUTTER" };

    for (int i = 0; i < 2; ++i)
    {
        const auto mode = (BackVoxProcessor::Mode) i;
        auto half = b.reduced (3.0f);
        half = i == 0 ? half.removeFromLeft (half.getWidth() * 0.5f) : half.removeFromRight (half.getWidth() * 0.5f);

        if (mode == current)
        {
            g.setColour (accentFor (mode));
            g.fillRoundedRectangle (half, half.getHeight() * 0.5f);
        }

        g.setColour (mode == current ? colours::background : colours::textDim);
        g.setFont (font (13.0f, true, 0.18f));
        g.drawText (names[i], half, juce::Justification::centred);
    }
}

void ModeSwitch::mouseDown (const juce::MouseEvent& e)
{
    vox.setMode (e.x < getWidth() / 2 ? BackVoxProcessor::Mode::backverb : BackVoxProcessor::Mode::stutter);
    repaint();
}

//==============================================================================
TempoBox::TempoBox (BackVoxProcessor& p) : vox (p)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void TempoBox::paint (juce::Graphics& g)
{
    const auto* lnf = dynamic_cast<LookAndFeel*> (&getLookAndFeel());
    const auto accent = lnf != nullptr ? lnf->accent : colours::backverb;
    const bool hostSync = vox.apvts.getRawParameterValue (ParamIDs::sync)->load() > 0.5f;

    auto b = getLocalBounds();
    auto bpmArea = b.removeFromLeft (b.getWidth() * 55 / 100);
    b.removeFromLeft (8);
    auto sigArea = b;

    auto drawBox = [&] (juce::Rectangle<int> area, const juce::String& title, const juce::String& value, const juce::String& tag)
    {
        g.setColour (colours::textDim);
        g.setFont (font (10.0f, true, 0.2f));
        g.drawText (title, area.removeFromTop (14), juce::Justification::centred);

        auto box = area.removeFromTop (28).toFloat();
        g.setColour (colours::knobBody);
        g.fillRoundedRectangle (box, 6.0f);
        g.setColour (colours::panelBorder.brighter (0.2f));
        g.drawRoundedRectangle (box.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (colours::text);
        g.setFont (font (15.0f, true));
        g.drawText (value, box, juce::Justification::centred);

        g.setColour (tag == "HOST" ? accent : colours::textDim);
        g.setFont (font (9.0f, true, 0.2f));
        g.drawText (tag, area, juce::Justification::centred);
    };

    drawBox (bpmArea, "BPM", juce::String (vox.getEffectiveBpm(), 1),
             hostSync && vox.hostProvidesTempo() ? "HOST" : "MANUAL");
    drawBox (sigArea, "TIME SIG", juce::String (vox.getTimeSigNumerator()) + "/" + juce::String (vox.getTimeSigDenominator()), {});
}

void TempoBox::mouseDown (const juce::MouseEvent&)
{
    dragStartBpm = (float) vox.getEffectiveBpm();
}

void TempoBox::mouseDrag (const juce::MouseEvent& e)
{
    auto* sync = vox.apvts.getParameter (ParamIDs::sync);
    auto* bpm = vox.apvts.getParameter (ParamIDs::bpm);
    const float sensitivity = e.mods.isShiftDown() ? 0.02f : 0.25f;
    const float newBpm = std::round ((dragStartBpm - (float) e.getDistanceFromDragStartY() * sensitivity) * 10.0f) / 10.0f;

    sync->setValueNotifyingHost (0.0f);
    bpm->setValueNotifyingHost (bpm->convertTo0to1 (newBpm));
    repaint();
}

void TempoBox::mouseDoubleClick (const juce::MouseEvent&)
{
    auto* sync = vox.apvts.getParameter (ParamIDs::sync);
    sync->setValueNotifyingHost (sync->getValue() > 0.5f ? 0.0f : 1.0f);
    repaint();
}

//==============================================================================
PresetBar::PresetBar (BackVoxProcessor& p) : vox (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PresetBar::resized()
{
    auto b = getLocalBounds();
    saveArea = b.removeFromRight (64);
    b.removeFromRight (8);
    nextArea = b.removeFromRight (26);
    prevArea = b.removeFromLeft (26);
    nameArea = b.reduced (4, 0);
}

void PresetBar::paint (juce::Graphics& g)
{
    const auto* lnf = dynamic_cast<LookAndFeel*> (&getLookAndFeel());
    const auto accent = lnf != nullptr ? lnf->accent : colours::backverb;

    auto pill = [&] (juce::Rectangle<int> r, bool filled)
    {
        const auto f = r.toFloat().reduced (0.5f);
        g.setColour (filled ? accent.withAlpha (0.18f) : colours::knobBody);
        g.fillRoundedRectangle (f, f.getHeight() * 0.5f);
        g.setColour (filled ? accent.withAlpha (0.6f) : colours::panelBorder.brighter (0.2f));
        g.drawRoundedRectangle (f, f.getHeight() * 0.5f, 1.0f);
    };

    for (auto r : { prevArea, nextArea })
        pill (r, false);
    pill (nameArea, false);
    pill (saveArea, true);

    auto arrow = [&] (juce::Rectangle<int> r, bool left)
    {
        const auto c = r.toFloat().getCentre();
        juce::Path p;
        p.startNewSubPath (c.x + (left ? 2.0f : -2.0f), c.y - 4.0f);
        p.lineTo (c.x + (left ? -2.0f : 2.0f), c.y);
        p.lineTo (c.x + (left ? 2.0f : -2.0f), c.y + 4.0f);
        g.setColour (accent);
        g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    arrow (prevArea, true);
    arrow (nextArea, false);

    auto nameBox = nameArea.reduced (14, 0);
    g.setColour (colours::textDim);
    g.setFont (font (9.5f, true, 0.2f));
    g.drawText ("PRESET", nameBox.removeFromLeft (54), juce::Justification::centredLeft);
    g.setColour (colours::text);
    g.setFont (font (12.5f, true));
    g.drawText (vox.presets.getCurrentName(), nameBox, juce::Justification::centredLeft, true);

    g.setColour (colours::text);
    g.setFont (font (11.0f, true, 0.15f));
    g.drawText ("SAVE", saveArea, juce::Justification::centred);
}

void PresetBar::mouseDown (const juce::MouseEvent& e)
{
    const int mode = (int) vox.getMode();

    if (prevArea.contains (e.getPosition()))       vox.presets.step (-1, mode);
    else if (nextArea.contains (e.getPosition()))  vox.presets.step (1, mode);
    else if (saveArea.contains (e.getPosition()))  { if (onSaveRequested != nullptr) onSaveRequested(); }
    else if (nameArea.contains (e.getPosition()))  showMenu();

    repaint();
}

void PresetBar::showMenu()
{
    const int mode = (int) vox.getMode();
    const auto list = vox.presets.getPresets (mode);
    const auto current = vox.presets.getCurrentName();

    juce::PopupMenu menu;
    menu.addSectionHeader (mode == 0 ? "BACKVERB  -  FACTORY" : "STUTTER  -  FACTORY");
    bool userHeader = false;

    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto& preset = list[(size_t) i];
        if (! preset.factory && ! userHeader)
        {
            menu.addSectionHeader ("USER");
            userHeader = true;
        }
        menu.addItem (i + 1, preset.name, true, preset.name == current);
    }

    menu.addSeparator();
    menu.addItem (1000, "Save preset...");
    menu.addItem (1001, "Open presets folder");

    juce::Component::SafePointer<PresetBar> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                        [safe, list] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            if (result == 1000)
                            {
                                if (safe->onSaveRequested != nullptr) safe->onSaveRequested();
                            }
                            else if (result == 1001)
                            {
                                auto folder = PresetManager::getUserFolder ((int) safe->vox.getMode());
                                folder.createDirectory();
                                folder.startAsProcess();
                            }
                            else if (result - 1 < (int) list.size())
                            {
                                safe->vox.presets.load (list[(size_t) (result - 1)]);
                            }

                            safe->repaint();
                        });
}

//==============================================================================
SavePresetOverlay::SavePresetOverlay (BackVoxProcessor& p) : vox (p)
{
    nameEditor.setFont (font (15.0f, true));
    nameEditor.setJustification (juce::Justification::centredLeft);
    nameEditor.setIndents (10, 8);
    nameEditor.setTextToShowWhenEmpty ("Preset name", colours::textDim);
    nameEditor.onReturnKey = [this] { commit(); };
    nameEditor.onEscapeKey = [this] { setVisible (false); };

    saveButton.onClick = [this] { commit(); };
    cancelButton.onClick = [this] { setVisible (false); };

    for (auto* c : { (juce::Component*) &nameEditor, (juce::Component*) &saveButton, (juce::Component*) &cancelButton })
        addAndMakeVisible (c);
}

void SavePresetOverlay::show()
{
    const auto current = vox.presets.getCurrentName();
    nameEditor.setText (current == "Init" ? juce::String() : current, false);
    nameEditor.selectAll();
    setVisible (true);
    toFront (true);
    nameEditor.grabKeyboardFocus();
}

juce::Rectangle<int> SavePresetOverlay::panelBounds() const
{
    return getLocalBounds().withSizeKeepingCentre (440, 200);
}

void SavePresetOverlay::resized()
{
    auto b = panelBounds().reduced (24);
    b.removeFromTop (34);
    nameEditor.setBounds (b.removeFromTop (38));
    b.removeFromTop (34);
    auto buttons = b.removeFromTop (34);
    saveButton.setBounds (buttons.removeFromRight (110));
    buttons.removeFromRight (10);
    cancelButton.setBounds (buttons.removeFromRight (110));
}

void SavePresetOverlay::paint (juce::Graphics& g)
{
    const auto* lnf = dynamic_cast<LookAndFeel*> (&getLookAndFeel());
    const auto accent = lnf != nullptr ? lnf->accent : colours::backverb;

    g.fillAll (juce::Colours::black.withAlpha (0.6f));
    const auto panel = panelBounds().toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (panel, 14.0f);
    g.setColour (accent.withAlpha (0.5f));
    g.drawRoundedRectangle (panel.reduced (0.5f), 14.0f, 1.2f);

    auto b = panelBounds().reduced (24);
    g.setColour (accent);
    g.setFont (font (12.0f, true, 0.25f));
    g.drawText (vox.getMode() == BackVoxProcessor::Mode::backverb ? "SAVE BACKVERB PRESET" : "SAVE STUTTER PRESET",
                b.removeFromTop (26), juce::Justification::centredLeft);

    b.removeFromTop (8 + 38 + 6);
    g.setColour (colours::textDim);
    g.setFont (font (11.0f));
    g.drawText ("Documents / skinboy.pro / SauceVox FX / Presets / " + juce::String (vox.getMode() == BackVoxProcessor::Mode::backverb ? "Backverb" : "Stutter"),
                b.removeFromTop (20), juce::Justification::centredLeft, true);

    saveButton.setColour (juce::TextButton::buttonColourId, accent.withAlpha (0.35f));
}

void SavePresetOverlay::commit()
{
    const auto file = vox.presets.save (nameEditor.getText(), (int) vox.getMode());
    if (! file.existsAsFile())
    {
        nameEditor.grabKeyboardFocus();
        return;
    }

    setVisible (false);
    if (onSaved != nullptr)
        onSaved (file);
}

//==============================================================================
WaveformView::WaveformView (BackVoxProcessor& p) : vox (p)
{
    setMouseCursor (juce::MouseCursor::IBeamCursor);
}

juce::Rectangle<float> WaveformView::waveArea() const
{
    return getLocalBounds().toFloat().reduced (12.0f, 22.0f);
}

int WaveformView::visibleSamples() const
{
    const int len = vox.getCaptureLength();
    if (vox.getCaptureState() != BackVoxProcessor::CaptureState::idle)
        return juce::jmax (len, (int) (vox.getCaptureSampleRate() * 8.0));
    return juce::jmax (len, 1);
}

float WaveformView::sampleToX (double sample) const
{
    const auto a = waveArea();
    return a.getX() + (float) (sample / visibleSamples()) * a.getWidth();
}

int WaveformView::xToSample (float x) const
{
    const auto a = waveArea();
    const double t = juce::jlimit (0.0, 1.0, (double) ((x - a.getX()) / a.getWidth()));
    return juce::jlimit (0, vox.getCaptureLength(), (int) std::round (t * visibleSamples()));
}

void WaveformView::rebuildPeaks()
{
    const int len = vox.getCaptureLength();
    const int width = (int) waveArea().getWidth();
    const int visible = visibleSamples();

    if (len == peaksForLength && width == peaksForWidth && vox.getCaptureState() == BackVoxProcessor::CaptureState::idle)
        return;

    peaksForLength = len;
    peaksForWidth = width;
    peaks.assign ((size_t) juce::jmax (0, width), { 0.0f, 0.0f });

    const auto& buf = vox.getCaptureBuffer();
    if (len <= 0 || buf.getNumChannels() < 2)
        return;

    const auto* l = buf.getReadPointer (0);
    const auto* r = buf.getReadPointer (1);

    for (int px = 0; px < width; ++px)
    {
        const int s0 = (int) ((double) px * visible / width);
        const int s1 = juce::jmin (len, (int) ((double) (px + 1) * visible / width));
        if (s0 >= len)
            break;

        const int stride = juce::jmax (1, (s1 - s0) / 96);
        float lo = 0.0f, hi = 0.0f;
        for (int i = s0; i < s1; i += stride)
        {
            const float v = 0.5f * (l[i] + r[i]);
            lo = juce::jmin (lo, v);
            hi = juce::jmax (hi, v);
        }
        peaks[(size_t) px] = { lo, hi };
    }
}

void WaveformView::paint (juce::Graphics& g)
{
    const auto* lnf = dynamic_cast<LookAndFeel*> (&getLookAndFeel());
    const auto accent = lnf != nullptr ? lnf->accent : colours::backverb;
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (juce::Colour (0xff0a0a0f));
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (accent.withAlpha (0.25f));
    g.drawRoundedRectangle (bounds, 12.0f, 1.2f);

    const auto area = waveArea();
    const int len = vox.getCaptureLength();
    const auto state = vox.getCaptureState();
    const double sr = vox.getCaptureSampleRate();

    // Beat grid aligned to the song position where the capture started.
    const double spb = vox.getSamplesPerBeat();
    const int visible = visibleSamples();
    if (len > 0 && visible / spb < 600.0)
    {
        const double startPpq = juce::jmax (0.0, vox.getCaptureStartPpq());
        const double qpb = vox.getTimeSigNumerator() * 4.0 / juce::jmax (1, vox.getTimeSigDenominator());

        for (double beat = std::ceil (startPpq); ; beat += 1.0)
        {
            const double sample = (beat - startPpq) * spb;
            if (sample > visible)
                break;

            const bool isBar = std::abs (std::fmod (beat, qpb)) < 1.0e-6;
            const float x = sampleToX (sample);
            g.setColour (juce::Colours::white.withAlpha (isBar ? 0.10f : 0.04f));
            g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
            g.setColour (accent.withAlpha (isBar ? 0.6f : 0.25f));
            g.fillRect (x - 0.5f, bounds.getY() + 8.0f, 1.0f, isBar ? 8.0f : 4.0f);
        }
    }

    // Selection plus a ghost of where the swell / stutter lands before the word.
    const auto sel = vox.getSelection();
    const bool hasSel = len > 0 && sel.getLength() > 0 && state == BackVoxProcessor::CaptureState::idle;
    const float selX0 = sampleToX (sel.getStart()), selX1 = sampleToX (sel.getEnd());

    if (hasSel)
    {
        if (vox.hasResult() && vox.getResultLeadIn() > 0)
        {
            const float leadX = juce::jmax (area.getX(), sampleToX (sel.getStart() - vox.getResultLeadIn()));
            const auto ghost = juce::Rectangle<float> (leadX, area.getY(), selX0 - leadX, area.getHeight());
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.0f), ghost.getX(), 0.0f,
                                                     accent.withAlpha (0.22f), ghost.getRight(), 0.0f, false));
            g.fillRect (ghost);
            g.setColour (accent.withAlpha (0.8f));
            g.setFont (font (9.5f, true, 0.2f));
            const auto tag = vox.getMode() == BackVoxProcessor::Mode::backverb ? "SWELL" : "STUTTER";
            if (ghost.getWidth() > 50.0f)
                g.drawText (tag, ghost.withHeight (14.0f).translated (0.0f, -15.0f), juce::Justification::centredRight);
        }

        g.setColour (accent.withAlpha (0.13f));
        g.fillRect (juce::Rectangle<float> (selX0, area.getY() - 6.0f, selX1 - selX0, area.getHeight() + 12.0f));
    }

    // Waveform.
    rebuildPeaks();
    const float mid = area.getCentreY();
    const float halfH = area.getHeight() * 0.5f;

    if (len == 0)
    {
        g.setColour (accent.withAlpha (0.3f));
        g.drawHorizontalLine ((int) mid, area.getX(), area.getRight());
    }

    for (size_t px = 0; px < peaks.size(); ++px)
    {
        const auto [lo, hi] = peaks[px];
        if (hi - lo <= 0.0f)
            continue;

        const float x = area.getX() + (float) px;
        const bool inside = hasSel && x >= selX0 && x <= selX1;
        g.setColour (inside ? accent.brighter (0.3f) : accent.withAlpha (hasSel ? 0.35f : 0.75f));
        const float top = mid - juce::jmin (1.0f, hi * 1.6f) * halfH;
        const float bottom = mid - juce::jmax (-1.0f, lo * 1.6f) * halfH;
        g.fillRect (x, top, 1.0f, juce::jmax (1.0f, bottom - top));
    }

    if (hasSel)
    {
        g.setColour (accent);
        for (float x : { selX0, selX1 })
        {
            g.fillRect (x - 1.0f, area.getY() - 6.0f, 2.0f, area.getHeight() + 12.0f);
            g.fillRoundedRectangle (x - 4.0f, area.getY() - 10.0f, 8.0f, 12.0f, 2.5f);
        }

        g.setColour (colours::text);
        g.setFont (font (10.0f, true, 0.15f));
        const auto label = "WORD " + juce::String (juce::roundToInt (sel.getLength() * 1000.0 / sr)) + " ms";
        g.drawText (label, juce::Rectangle<float> (selX0 + 6.0f, area.getBottom() + 4.0f, 120.0f, 14.0f),
                    juce::Justification::centredLeft);
    }

    // Playhead.
    const auto source = vox.getPlaySource();
    if (source != BackVoxProcessor::PlaySource::none && hasSel)
    {
        const double pos = source == BackVoxProcessor::PlaySource::word
                         ? sel.getStart() + vox.getPlayPosition()
                         : sel.getStart() - vox.getResultLeadIn() + vox.getPlayPosition();
        const float x = sampleToX (pos);
        if (x >= area.getX() && x <= area.getRight())
        {
            g.setColour (colours::text);
            g.fillRect (x - 0.75f, bounds.getY() + 4.0f, 1.5f, bounds.getHeight() - 8.0f);
        }
    }

    // Status overlays.
    g.setFont (font (12.0f, true, 0.15f));
    if (state == BackVoxProcessor::CaptureState::recording)
    {
        g.setColour (colours::record);
        g.fillEllipse (area.getX(), bounds.getY() + 9.0f, 8.0f, 8.0f);
        g.drawText ("REC  " + juce::String (len / sr, 1) + " s", juce::Rectangle<float> (area.getX() + 14.0f, bounds.getY() + 5.0f, 200.0f, 16.0f),
                    juce::Justification::centredLeft);
    }
    else if (state == BackVoxProcessor::CaptureState::armed)
    {
        g.setColour (colours::record.withAlpha ((juce::Time::getMillisecondCounter() / 450) % 2 ? 1.0f : 0.45f));
        g.drawText ("ARMED  -  PRESS PLAY IN YOUR DAW", area, juce::Justification::centred);
    }
    else if (len == 0)
    {
        g.setColour (colours::textDim);
        g.drawText ("PRESS CAPTURE, THEN PLAY THE VOCAL IN YOUR DAW", area.translated (0.0f, -18.0f), juce::Justification::centred);
    }
    else
    {
        g.setColour (colours::textDim.withAlpha (0.8f));
        g.setFont (font (10.5f));
        g.drawText ("Click a word to select it  -  drag to set a range  -  drag the edges to trim",
                    juce::Rectangle<float> (area.getX(), bounds.getY() + 4.0f, area.getWidth(), 16.0f), juce::Justification::centredRight);
    }
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    dragMode = DragMode::none;
    if (vox.getCaptureLength() == 0 || vox.getCaptureState() != BackVoxProcessor::CaptureState::idle)
        return;

    const auto sel = vox.getSelection();
    const float x = (float) e.x;

    if (sel.getLength() > 0 && std::abs (x - sampleToX (sel.getStart())) < 7.0f)
    {
        dragMode = DragMode::start;
        anchorSample = sel.getEnd();
    }
    else if (sel.getLength() > 0 && std::abs (x - sampleToX (sel.getEnd())) < 7.0f)
    {
        dragMode = DragMode::end;
        anchorSample = sel.getStart();
    }
    else
    {
        dragMode = DragMode::create;
        anchorSample = xToSample (x);
    }
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::none || (dragMode == DragMode::create && e.getDistanceFromDragStart() < 3))
        return;

    const int s = xToSample ((float) e.x);
    vox.setSelection ({ juce::jmin (anchorSample, s), juce::jmax (anchorSample, s) });
    repaint();
}

void WaveformView::mouseUp (const juce::MouseEvent& e)
{
    // A plain click snaps the selection to the word under the cursor.
    if (dragMode == DragMode::create && ! e.mouseWasDraggedSinceMouseDown())
        vox.detectWordAt (xToSample ((float) e.x));

    dragMode = DragMode::none;
    repaint();
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent& e)
{
    vox.detectWordAt (xToSample ((float) e.x));
    repaint();
}

void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    const auto sel = vox.getSelection();
    const bool nearEdge = sel.getLength() > 0
                       && (std::abs ((float) e.x - sampleToX (sel.getStart())) < 7.0f
                           || std::abs ((float) e.x - sampleToX (sel.getEnd())) < 7.0f);
    setMouseCursor (nearEdge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::IBeamCursor);
}

} // namespace ui

//==============================================================================
BackVoxEditor::BackVoxEditor (BackVoxProcessor& p)
    : AudioProcessorEditor (p), vox (p),
      bvWet      (p.apvts, ParamIDs::bvWet,      "WET"),
      bvDry      (p.apvts, ParamIDs::bvDry,      "DRY"),
      bvTail     (p.apvts, ParamIDs::bvTail,     "TAIL"),
      bvDecay    (p.apvts, ParamIDs::bvDecay,    "DECAY", true),
      bvSize     (p.apvts, ParamIDs::bvSize,     "SIZE"),
      bvPredelay (p.apvts, ParamIDs::bvPredelay, "PREDELAY"),
      bvWidth    (p.apvts, ParamIDs::bvWidth,    "WIDTH"),
      bvDiff     (p.apvts, ParamIDs::bvDiff,     "DIFFUSE"),
      bvLowCut   (p.apvts, ParamIDs::bvLowCut,   "LOW CUT"),
      bvHighCut  (p.apvts, ParamIDs::bvHighCut,  "HIGH CUT"),
      bvModRate  (p.apvts, ParamIDs::bvModRate,  "RATE"),
      bvModDepth (p.apvts, ParamIDs::bvModDepth, "DEPTH"),
      bvPanFrom  (p.apvts, ParamIDs::bvPanFrom,  "FROM"),
      bvPanTo    (p.apvts, ParamIDs::bvPanTo,    "TO"),
      bvLength   (p.apvts, ParamIDs::bvLength,   "LENGTH"),
      bvChoke    (p.apvts, ParamIDs::bvChoke,    "CHOKE"),
      stRepeats  (p.apvts, ParamIDs::stRepeats,  "REPEATS"),
      stRate     (p.apvts, ParamIDs::stRate,     "RATE"),
      stPanMode  (p.apvts, ParamIDs::stPanMode,  "PAN MODE"),
      stGate     (p.apvts, ParamIDs::stGate,     "GATE"),
      stTrim     (p.apvts, ParamIDs::stTrim,     "TRIM"),
      stFadeIn   (p.apvts, ParamIDs::stFadeIn,   "FADE IN"),
      stPan      (p.apvts, ParamIDs::stPan,      "PAN"),
      stPitch    (p.apvts, ParamIDs::stPitch,    "PITCH"),
      stChOn     (p.apvts, ParamIDs::stChOn),
      stPhOn     (p.apvts, ParamIDs::stPhOn),
      stBvOn     (p.apvts, ParamIDs::stBvOn),
      stChDepth  (p.apvts, ParamIDs::stChDepth,  "DEPTH"),
      stChMix    (p.apvts, ParamIDs::stChMix,    "MIX"),
      stPhTone   (p.apvts, ParamIDs::stPhTone,   "TONE"),
      stPhMix    (p.apvts, ParamIDs::stPhMix,    "MIX"),
      stBvSize   (p.apvts, ParamIDs::stBvSize,   "SIZE"),
      stBvMix    (p.apvts, ParamIDs::stBvMix,    "MIX"),
      output     (p.apvts, ParamIDs::output,     "OUTPUT")
{
    setLookAndFeel (&lnf);

    backverbControls = { &bvWet, &bvDry, &bvTail, &bvDecay, &bvSize, &bvPredelay, &bvWidth, &bvDiff, &bvLowCut,
                         &bvHighCut, &bvModRate, &bvModDepth, &bvPanFrom, &bvPanTo, &bvLength, &bvChoke };
    stutterControls  = { &stRepeats, &stRate, &stPanMode, &stGate, &stTrim, &stFadeIn, &stPan, &stPitch,
                         &stChOn, &stPhOn, &stBvOn, &stChDepth, &stChMix, &stPhTone, &stPhMix, &stBvSize, &stBvMix };

    for (auto* c : backverbControls) addChildComponent (c);
    for (auto* c : stutterControls)  addChildComponent (c);

    for (juce::Component* c : { (juce::Component*) &modeSwitch, (juce::Component*) &presetBar, (juce::Component*) &tempoBox, (juce::Component*) &waveform,
                                (juce::Component*) &captureButton, (juce::Component*) &playWordButton,
                                (juce::Component*) &previewButton, (juce::Component*) &dragButton, (juce::Component*) &output })
        addAndMakeVisible (c);

    addChildComponent (saveOverlay);
    presetBar.onSaveRequested = [this] { saveOverlay.show(); };
    saveOverlay.onSaved = [this] (const juce::File& f) { showStatus ("Preset saved: " + f.getFileNameWithoutExtension()); };

    captureButton.activeColour = ui::colours::record;
    captureButton.onClick = [this] { vox.toggleCapture(); };

    playWordButton.onClick = [this]
    {
        if (vox.getPlaySource() == BackVoxProcessor::PlaySource::word)
            vox.stopPlayback();
        else
            vox.play (BackVoxProcessor::PlaySource::word);
    };

    previewButton.onClick = [this]
    {
        if (vox.getPlaySource() == BackVoxProcessor::PlaySource::result)
            vox.stopPlayback();
        else
            vox.play (BackVoxProcessor::PlaySource::result);
    };

    dragButton.createFile = [this] { return vox.exportResult(); };
    dragButton.onDragStarted = [this] (const juce::File& f) { showStatus ("Dropped " + f.getFileName() + "  (also saved in Music/SauceVox FX)"); };
    dragButton.onClick = [this]
    {
        if (dragButton.wasDragged())
            return;

        const auto file = vox.exportResult();
        if (file.existsAsFile())
        {
            file.revealToUser();
            showStatus ("Saved " + file.getFileName() + " in Music/SauceVox FX");
        }
        else
        {
            showStatus ("Capture a vocal and select a word first");
        }
    };

    setSize (editorW, editorH);
    updateMode();
    startTimerHz (30);
}

BackVoxEditor::~BackVoxEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

juce::Rectangle<int> BackVoxEditor::addSection (juce::Rectangle<int> bounds, const juce::String& title, juce::Component* headerSwitch)
{
    sections.push_back ({ bounds, title });
    if (headerSwitch != nullptr)
        headerSwitch->setBounds (bounds.getRight() - 52, bounds.getY() + 7, 40, 20);
    return bounds.reduced (8, 6).withTrimmedTop (22);
}

void BackVoxEditor::layoutRow (juce::Rectangle<int> area, std::initializer_list<juce::Component*> items)
{
    const int w = area.getWidth() / (int) items.size();
    for (auto* c : items)
        c->setBounds (area.removeFromLeft (w).reduced (3, 0));
}

void BackVoxEditor::resized()
{
    sections.clear();

    modeSwitch.setBounds (juce::Rectangle<int> (300, 36).withCentre ({ editorW / 2, headerY + headerH / 2 - 2 }));
    tempoBox.setBounds (editorW - margin - 190, headerY, 190, headerH + 4);
    waveform.setBounds (margin, waveY, editorW - 2 * margin, waveH);
    presetBar.setBounds (editorW - margin - 440, sourceY - 3, 440, sourceH + 4);
    saveOverlay.setBounds (getLocalBounds());

    auto buttons = juce::Rectangle<int> (margin, buttonsY, editorW - 2 * margin, buttonsH);
    const int bw = (buttons.getWidth() - 3 * 12) / 4;
    for (auto* b : { (juce::Component*) &captureButton, (juce::Component*) &playWordButton, (juce::Component*) &previewButton, (juce::Component*) &dragButton })
    {
        b->setBounds (buttons.removeFromLeft (bw));
        buttons.removeFromLeft (12);
    }

    auto c = juce::Rectangle<int> (margin, controlsY, editorW - 2 * margin, editorH - footerH - controlsY - 6);
    const int rowH = (c.getHeight() - gap) / 2;

    if (shownMode == BackVoxProcessor::Mode::backverb)
    {
        auto left = c.removeFromLeft (222);
        layoutRow (addSection (left.removeFromTop (rowH), "MIX"), { &bvWet, &bvDry, &bvTail });
        left.removeFromTop (gap);
        layoutRow (addSection (left, "EQ"), { &bvLowCut, &bvHighCut });

        c.removeFromLeft (gap);
        bvDecay.setBounds (addSection (c.removeFromLeft (210), "TIME").reduced (6, 4));

        c.removeFromLeft (gap);
        auto row1 = c.removeFromTop (rowH);
        c.removeFromTop (gap);
        auto row2 = c;

        layoutRow (addSection (row1.removeFromLeft (row1.getWidth() * 62 / 100), "SPACE"), { &bvSize, &bvPredelay, &bvWidth, &bvDiff });
        row1.removeFromLeft (gap);
        layoutRow (addSection (row1, "SWELL"), { &bvLength, &bvChoke });

        const int modW = (row2.getWidth() - 2 * gap) * 38 / 100;
        layoutRow (addSection (row2.removeFromLeft (modW), "MOD"), { &bvModRate, &bvModDepth });
        row2.removeFromLeft (gap);
        layoutRow (addSection (row2.removeFromLeft (modW), "PAN SWEEP"), { &bvPanFrom, &bvPanTo });
        row2.removeFromLeft (gap);
        layoutRow (addSection (row2, "LEVEL"), { &output });
    }
    else
    {
        auto row1 = c.removeFromTop (rowH);
        c.removeFromTop (gap);
        auto row2 = c;

        layoutRow (addSection (row1.removeFromLeft ((row1.getWidth() - gap) / 2), "STUTTER"), { &stRepeats, &stRate, &stGate, &stTrim });
        row1.removeFromLeft (gap);
        layoutRow (addSection (row1, "SHAPE"), { &stFadeIn, &stPan, &stPanMode, &stPitch, &output });

        const int ew = (row2.getWidth() - 2 * gap) / 3;
        layoutRow (addSection (row2.removeFromLeft (ew), "CHORUS", &stChOn), { &stChDepth, &stChMix });
        row2.removeFromLeft (gap);
        layoutRow (addSection (row2.removeFromLeft (ew), "PHONE", &stPhOn), { &stPhTone, &stPhMix });
        row2.removeFromLeft (gap);
        layoutRow (addSection (row2, "BACKVERB", &stBvOn), { &stBvSize, &stBvMix });
    }
}

void BackVoxEditor::updateMode()
{
    shownMode = vox.getMode();
    const bool isBackverb = shownMode == BackVoxProcessor::Mode::backverb;

    lnf.setAccent (accentFor (shownMode));
    for (auto* c : backverbControls) c->setVisible (isBackverb);
    for (auto* c : stutterControls)  c->setVisible (! isBackverb);

    previewButton.activeColour = playWordButton.activeColour = accentFor (shownMode);
    resized();
    sendLookAndFeelChange();
    repaint();
}

void BackVoxEditor::showStatus (const juce::String& text)
{
    status = text;
    statusTime = juce::Time::getMillisecondCounter();
    repaint (0, editorH - footerH, editorW, footerH);
}

juce::String BackVoxEditor::sourceDescription() const
{
    const int len = vox.getCaptureLength();
    if (len == 0)
        return "NO TAKE";

    const double sr = vox.getCaptureSampleRate();
    const auto sel = vox.getSelection();
    return juce::String (len / sr, 1) + " s TAKE   |   WORD " + juce::String (juce::roundToInt (sel.getLength() * 1000.0 / sr)) + " ms";
}

void BackVoxEditor::timerCallback()
{
    vox.renderIfNeeded();

    if (vox.getMode() != shownMode)
        updateMode();

    using CS = BackVoxProcessor::CaptureState;
    const auto state = vox.getCaptureState();
    captureButton.active = state != CS::idle;
    captureButton.blinking = state == CS::armed;
    captureButton.label = state == CS::recording ? "STOP" : state == CS::armed ? "ARMED" : "CAPTURE";

    const auto source = vox.getPlaySource();
    const bool ready = state == CS::idle && vox.getSelection().getLength() > 0;
    playWordButton.active = source == BackVoxProcessor::PlaySource::word;
    previewButton.active = source == BackVoxProcessor::PlaySource::result;
    playWordButton.setEnabled (ready);
    previewButton.setEnabled (ready && vox.hasResult());
    dragButton.setEnabled (ready && vox.hasResult());

    for (auto* b : { &captureButton, &playWordButton, &previewButton, (ui::ActionButton*) &dragButton })
        b->repaint();
    presetBar.repaint();

    waveform.repaint();
    tempoBox.repaint();
    modeSwitch.repaint();

    const auto footer = status + vox.describeDropPosition() + juce::String (vox.getResultLeadIn()) + "/" + juce::String (vox.getResultLength());
    const auto source2 = sourceDescription();
    if (footer != lastFooter || source2 != lastSource
        || (status.isNotEmpty() && juce::Time::getMillisecondCounter() - statusTime > 5000))
    {
        if (juce::Time::getMillisecondCounter() - statusTime > 5000)
            status.clear();

        lastFooter = footer;
        lastSource = source2;
        repaint (0, sourceY - 4, editorW, sourceH + 8);
        repaint (0, editorH - footerH - 4, editorW, footerH + 4);
    }
}

void BackVoxEditor::paint (juce::Graphics& g)
{
    using namespace ui;
    const auto accent = lnf.accent;

    g.fillAll (colours::background);
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.13f), 0.0f, 0.0f,
                                             accent.withAlpha (0.0f), 0.0f, 340.0f, false));
    g.fillRect (getLocalBounds());

    // Logo.
    {
        const float heights[] = { 0.35f, 0.7f, 1.0f, 0.55f, 0.8f, 0.4f };
        const float iconX = (float) margin, iconCy = (float) headerY + 22.0f;
        g.setColour (accent);
        for (int i = 0; i < 6; ++i)
        {
            const float h = 28.0f * heights[i];
            g.fillRoundedRectangle (iconX + (float) i * 5.0f, iconCy - h * 0.5f, 3.0f, h, 1.5f);
        }

        const auto titleFont = font (30.0f, true, -0.01f);
        const float x = iconX + 40.0f;
        const float sauceW = juce::GlyphArrangement::getStringWidth (titleFont, "Sauce");
        const float voxW = juce::GlyphArrangement::getStringWidth (titleFont, "Vox");
        g.setFont (titleFont);
        g.setColour (colours::text);
        g.drawText ("Sauce", juce::Rectangle<float> (x, (float) headerY + 4.0f, sauceW + 2.0f, 36.0f), juce::Justification::centredLeft);
        g.setColour (accent);
        g.drawText ("Vox", juce::Rectangle<float> (x + sauceW, (float) headerY + 4.0f, voxW + 2.0f, 36.0f), juce::Justification::centredLeft);

        const auto fx = juce::Rectangle<float> (x + sauceW + voxW + 8.0f, (float) headerY + 13.0f, 30.0f, 18.0f);
        g.setColour (accent.withAlpha (0.18f));
        g.fillRoundedRectangle (fx, 5.0f);
        g.setColour (accent);
        g.drawRoundedRectangle (fx.reduced (0.5f), 5.0f, 1.0f);
        g.setFont (font (11.0f, true, 0.1f));
        g.drawText ("FX", fx, juce::Justification::centred);

        g.setColour (colours::textDim);
        g.setFont (font (9.5f, true, 0.35f));
        g.drawText ("BY SKINBOY.PRO", juce::Rectangle<float> (x + 1.0f, (float) headerY + 38.0f, 260.0f, 12.0f),
                    juce::Justification::centredLeft);
    }

    // Source row.
    {
        auto row = juce::Rectangle<int> (margin, sourceY, editorW - 2 * margin, sourceH);
        g.setColour (colours::textDim);
        g.setFont (font (10.5f, true, 0.2f));
        g.drawText ("SOURCE", row.removeFromLeft (64), juce::Justification::centredLeft);

        const auto text = sourceDescription();
        const auto pillFont = font (11.0f, true, 0.08f);
        const auto pill = row.removeFromLeft ((int) juce::GlyphArrangement::getStringWidth (pillFont, text) + 30).toFloat();
        g.setColour (colours::knobBody);
        g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
        g.setColour (accent.withAlpha (0.35f));
        g.drawRoundedRectangle (pill.reduced (0.5f), pill.getHeight() * 0.5f, 1.0f);
        g.setColour (colours::text);
        g.setFont (pillFont);
        g.drawText (text, pill, juce::Justification::centred);
    }

    // Sections.
    for (const auto& s : sections)
    {
        const auto r = s.bounds.toFloat();
        g.setColour (colours::panel.withAlpha (0.92f));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (colours::panelBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (accent);
        g.setFont (font (11.0f, true, 0.25f));
        g.drawText (s.title, r.reduced (12.0f, 8.0f).withHeight (16.0f), juce::Justification::centredLeft);
    }

    // Footer.
    {
        auto row = juce::Rectangle<int> (margin, editorH - footerH, editorW - 2 * margin, footerH - 6);
        g.setColour (colours::panelBorder);
        g.drawHorizontalLine (row.getY() - 2, (float) margin, (float) (editorW - margin));

        g.setFont (font (11.0f, true, 0.15f));
        g.setColour (colours::textDim);
        g.drawText (juce::String ("MODE: ") + (shownMode == BackVoxProcessor::Mode::backverb ? "Backverb" : "Stutter"),
                    row.removeFromLeft (180), juce::Justification::centredLeft);
        g.drawText ("v" JucePlugin_VersionString "  -  0 ms LATENCY", row.removeFromRight (200), juce::Justification::centredRight);

        juce::String hint = status;
        if (hint.isEmpty() && vox.hasResult())
        {
            const auto drop = vox.describeDropPosition();
            const double leadBeats = vox.getResultLeadIn() / vox.getSamplesPerBeat();
            const bool endsOnWord = vox.getResultLength() <= vox.getResultLeadIn();
            hint = drop.isNotEmpty() ? "Drop the WAV at  " + drop + (endsOnWord ? "  -  it ends right on the word"
                                                                                 : "  -  wet tail only after the word")
                                     : (endsOnWord ? "WAV is " + formatBeats (leadBeats) + " long, ends right on the word"
                                                   : "The word starts " + formatBeats (leadBeats) + " into the WAV (no dry)");
        }

        g.setColour (status.isNotEmpty() ? accent : colours::text.withAlpha (0.75f));
        g.drawText (hint, row, juce::Justification::centred);
    }
}
