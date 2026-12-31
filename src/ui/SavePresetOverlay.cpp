#include "ui/SavePresetOverlay.h"
#include "ui/CratewarmerLookAndFeel.h"

namespace cratewarmer::ui
{
SavePresetOverlay::SavePresetOverlay()
{
    setWantsKeyboardFocus(true);

    nameEditor_.setFont(makeRetroFont(12.5f, true));
    nameEditor_.setColour(juce::TextEditor::backgroundColourId, Palette::kLcdBg);
    nameEditor_.setColour(juce::TextEditor::textColourId, Palette::kPhosphorBright);
    nameEditor_.setColour(juce::TextEditor::outlineColourId, Palette::kPhosphorDim);
    nameEditor_.setColour(juce::TextEditor::focusedOutlineColourId, Palette::kPhosphor);
    nameEditor_.setColour(juce::CaretComponent::caretColourId, Palette::kPhosphorBright);
    nameEditor_.setSelectAllWhenFocused(true);
    nameEditor_.onReturnKey = [this] { confirmSave(); };
    nameEditor_.onEscapeKey = [this] {
        if (onCloseRequested)
            onCloseRequested();
    };
    addAndMakeVisible(nameEditor_);

    for (const auto& cat : categories_)
    {
        auto btn = std::make_unique<juce::TextButton>(cat.toLowerCase());
        btn->setClickingTogglesState(false);
        btn->setColour(juce::TextButton::buttonColourId, Palette::kPanelRecessed);
        btn->setColour(juce::TextButton::textColourOffId, Palette::kIvoryMuted);
        btn->onClick = [this, cat] {
            selectedCategory_ = cat;
            for (size_t i = 0; i < catButtons_.size(); ++i)
                catButtons_[i]->setToggleState(categories_[static_cast<int>(i)] == selectedCategory_, juce::dontSendNotification);
            repaint();
        };
        if (cat == selectedCategory_)
            btn->setToggleState(true, juce::dontSendNotification);
        addAndMakeVisible(*btn);
        catButtons_.push_back(std::move(btn));
    }

    saveBtn_.setColour(juce::TextButton::buttonColourId, Palette::kLcdBg);
    saveBtn_.setColour(juce::TextButton::textColourOffId, Palette::kPhosphorBright);
    saveBtn_.onClick = [this] { confirmSave(); };
    addAndMakeVisible(saveBtn_);

    cancelBtn_.setColour(juce::TextButton::buttonColourId, Palette::kPanelRecessed);
    cancelBtn_.setColour(juce::TextButton::textColourOffId, Palette::kIvory);
    cancelBtn_.onClick = [this] {
        if (onCloseRequested)
            onCloseRequested();
    };
    addAndMakeVisible(cancelBtn_);
}

void SavePresetOverlay::openWithDefaultName(const juce::String& defaultName)
{
    nameEditor_.setText(defaultName, false);
    selectedCategory_ = "User";
    for (size_t i = 0; i < catButtons_.size(); ++i)
        catButtons_[i]->setToggleState(i == 0, juce::dontSendNotification);
    nameEditor_.grabKeyboardFocus();
    nameEditor_.selectAll();
    repaint();
}

void SavePresetOverlay::confirmSave()
{
    const auto trimmed = nameEditor_.getText().trim();
    if (trimmed.isEmpty())
        return;
    if (onSaveConfirmed)
        onSaveConfirmed(trimmed, selectedCategory_);
}

void SavePresetOverlay::resized()
{
    const auto b = getLocalBounds().toFloat();
    constexpr float w = 440.0f;
    constexpr float h = 236.0f;
    dialogBounds_ = { b.getCentreX() - w * 0.5f, b.getCentreY() - h * 0.5f, w, h };

    const int x = static_cast<int>(dialogBounds_.getX()) + 20;
    const int y = static_cast<int>(dialogBounds_.getY());
    const int innerW = static_cast<int>(w) - 40;

    nameEditor_.setBounds(x, y + 60, innerW, 28);

    // 2 rows x 4 category pills
    const int pillGap = 6;
    const int pillW = (innerW - pillGap * 3) / 4;
    for (size_t i = 0; i < catButtons_.size(); ++i)
    {
        const int col = static_cast<int>(i % 4);
        const int row = static_cast<int>(i / 4);
        catButtons_[i]->setBounds(x + col * (pillW + pillGap), y + 114 + row * 28, pillW, 23);
    }

    cancelBtn_.setBounds(x + innerW - 166, y + static_cast<int>(h) - 42, 78, 26);
    saveBtn_.setBounds(x + innerW - 80, y + static_cast<int>(h) - 42, 80, 26);
}

void SavePresetOverlay::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xc4080a09));

    drawHardwarePanel(g, dialogBounds_, 7.0f, true, nullptr, false, true);

    const int x = static_cast<int>(dialogBounds_.getX()) + 20;
    const int y = static_cast<int>(dialogBounds_.getY());
    const int innerW = static_cast<int>(dialogBounds_.getWidth()) - 40;

    g.setColour(Palette::kPhosphorBright);
    g.setFont(makeRetroFont(13.5f, true));
    g.drawText("save user preset", x, y + 14, innerW, 20, juce::Justification::centredLeft, false);

    g.setColour(Palette::kPanelBevelDark.withAlpha(0.9f));
    g.drawHorizontalLine(y + 38, dialogBounds_.getX() + 14.0f, dialogBounds_.getRight() - 14.0f);

    g.setColour(Palette::kIvoryMuted);
    g.setFont(makeRetroFont(9.2f, true));
    g.drawText("preset name:", x, y + 44, innerW, 14, juce::Justification::centredLeft, false);
    g.drawText("category:", x, y + 96, innerW, 14, juce::Justification::centredLeft, false);
}

void SavePresetOverlay::mouseDown(const juce::MouseEvent& e)
{
    if (!dialogBounds_.contains(e.position) && onCloseRequested)
        onCloseRequested();
}

bool SavePresetOverlay::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (onCloseRequested)
            onCloseRequested();
        return true;
    }
    if (key == juce::KeyPress::returnKey)
    {
        confirmSave();
        return true;
    }
    return false;
}
} // namespace cratewarmer::ui
