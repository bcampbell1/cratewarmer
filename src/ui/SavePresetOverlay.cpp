#include "ui/SavePresetOverlay.h"
#include "ui/CratewarmerLookAndFeel.h"

namespace cratewarmer::ui
{
SavePresetOverlay::SavePresetOverlay()
{
    setWantsKeyboardFocus(true);

    nameEditor_.setFont(makeRetroFont(12.0f, true));
    nameEditor_.setColour(juce::TextEditor::backgroundColourId, Palette::kLcdBoxBg);
    nameEditor_.setColour(juce::TextEditor::textColourId, Palette::kTeal);
    nameEditor_.setColour(juce::TextEditor::outlineColourId, Palette::kLcdBorder);
    nameEditor_.setColour(juce::TextEditor::focusedOutlineColourId, Palette::kTeal);
    nameEditor_.setColour(juce::CaretComponent::caretColourId, Palette::kTealBright);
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

    saveBtn_.setComponentID("darkKey");
    saveBtn_.setToggleState(true, juce::dontSendNotification); // crimson primary action
    saveBtn_.onClick = [this] { confirmSave(); };
    addAndMakeVisible(saveBtn_);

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
    constexpr float w = 520.0f;
    constexpr float h = 248.0f;
    dialogBounds_ = { b.getCentreX() - w * 0.5f, b.getCentreY() - h * 0.5f, w, h };

    const int x = static_cast<int>(dialogBounds_.getX()) + 20;
    const int y = static_cast<int>(dialogBounds_.getY());
    const int innerW = static_cast<int>(w) - 40;

    nameEditor_.setBounds(x, y + 66, innerW, 28);

    // 2 rows x 5 category pills
    const int pillGap = 6;
    const int cols = 5;
    const int pillW = (innerW - pillGap * (cols - 1)) / cols;
    for (size_t i = 0; i < catButtons_.size(); ++i)
    {
        const int col = static_cast<int>(i % cols);
        const int row = static_cast<int>(i / cols);
        catButtons_[i]->setBounds(x + col * (pillW + pillGap), y + 120 + row * 28, pillW, 23);
    }

    cancelBtn_.setBounds(x + innerW - 166, y + static_cast<int>(h) - 40, 78, 26);
    saveBtn_.setBounds(x + innerW - 80, y + static_cast<int>(h) - 40, 80, 26);
}

void SavePresetOverlay::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xa816191b));

    drawMpcPanel(g, dialogBounds_, 5.0f, false);
    drawDarkBand(g, dialogBounds_.withHeight(40.0f), 5.0f, true);

    const int x = static_cast<int>(dialogBounds_.getX()) + 20;
    const int y = static_cast<int>(dialogBounds_.getY());
    const int innerW = static_cast<int>(dialogBounds_.getWidth()) - 40;

    g.setColour(Palette::kWordmarkLight);
    g.setFont(makeRetroFont(12.2f, true));
    g.drawText("save user preset", x, y + 10, innerW, 20, juce::Justification::centredLeft, false);

    g.setColour(Palette::kInkSub);
    g.setFont(makeRetroFont(8.8f, true));
    g.drawText("preset name:", x, y + 50, innerW, 14, juce::Justification::centredLeft, false);
    g.drawText("category:", x, y + 102, innerW, 14, juce::Justification::centredLeft, false);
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
