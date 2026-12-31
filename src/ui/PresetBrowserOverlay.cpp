#include "ui/PresetBrowserOverlay.h"
#include "ui/CratewarmerLookAndFeel.h"

namespace cratewarmer::ui
{
PresetBrowserOverlay::PresetBrowserOverlay(PresetManager& presetManager)
    : presetManager_(presetManager)
{
    titleLabel_.setFont(makeRetroFont(14.0f, true));
    titleLabel_.setColour(juce::Label::textColourId, Palette::kPhosphorBright);
    addAndMakeVisible(titleLabel_);

    searchBox_.setFont(makeRetroFont(11.0f, false));
    searchBox_.setTextToShowWhenEmpty("search presets...", Palette::kIvoryDim);
    searchBox_.onTextChange = [this] { refreshList(); };
    addAndMakeVisible(searchBox_);

    deleteBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a1916));
    deleteBtn_.setColour(juce::TextButton::textColourOffId, Palette::kWarnRed);
    deleteBtn_.onClick = [this] {
        const int row = listBox_.getSelectedRow();
        if (row >= 0 && row < static_cast<int>(filteredIndices_.size()))
        {
            const int idx = filteredIndices_[static_cast<size_t>(row)];
            if (presetManager_.deleteUserPreset(idx))
                refreshList();
        }
    };
    addAndMakeVisible(deleteBtn_);

    closeBtn_.setColour(juce::TextButton::buttonColourId, Palette::kPanelRecessed);
    closeBtn_.setColour(juce::TextButton::textColourOffId, Palette::kIvory);
    closeBtn_.onClick = [this] {
        if (onCloseRequested)
            onCloseRequested();
    };
    addAndMakeVisible(closeBtn_);

    for (const auto& cat : presetManager_.getCategories())
    {
        auto btn = std::make_unique<juce::TextButton>(cat.toLowerCase());
        btn->setColour(juce::TextButton::buttonColourId, Palette::kPanelRecessed);
        btn->setColour(juce::TextButton::textColourOffId, Palette::kIvoryMuted);
        btn->onClick = [this, cat] {
            activeCategory_ = cat;
            for (auto& cb : categoryButtons_)
                cb->setToggleState(cb->getButtonText().equalsIgnoreCase(activeCategory_), juce::dontSendNotification);
            refreshList();
        };
        addAndMakeVisible(*btn);
        categoryButtons_.push_back(std::move(btn));
    }
    if (!categoryButtons_.empty())
        categoryButtons_.front()->setToggleState(true, juce::dontSendNotification);

    listBox_.setModel(this);
    listBox_.setRowHeight(44);
    listBox_.setColour(juce::ListBox::backgroundColourId, Palette::kLcdBg);
    listBox_.setColour(juce::ListBox::outlineColourId, Palette::kPhosphorDim);
    listBox_.setOutlineThickness(1);
    addAndMakeVisible(listBox_);

    refreshList();
}

void PresetBrowserOverlay::refreshList()
{
    presetManager_.refreshUserPresets();
    filteredIndices_ = presetManager_.getIndicesForCategory(activeCategory_, searchBox_.getText());
    listBox_.updateContent();

    const int current = presetManager_.getCurrentIndex();
    int selectedRow = -1;
    for (size_t i = 0; i < filteredIndices_.size(); ++i)
    {
        if (filteredIndices_[i] == current)
        {
            selectedRow = static_cast<int>(i);
            break;
        }
    }
    if (selectedRow >= 0)
        listBox_.selectRow(selectedRow);
    repaint();
}

int PresetBrowserOverlay::getNumRows()
{
    return static_cast<int>(filteredIndices_.size());
}

void PresetBrowserOverlay::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= static_cast<int>(filteredIndices_.size()))
        return;

    const auto& entry = presetManager_.getAllPresets()[static_cast<size_t>(filteredIndices_[static_cast<size_t>(row)])];
    const bool isCurrent = (filteredIndices_[static_cast<size_t>(row)] == presetManager_.getCurrentIndex());

    if (selected || isCurrent)
    {
        g.setColour(Palette::kPhosphor.withAlpha(isCurrent ? 0.22f : 0.12f));
        g.fillRect(0, 0, width, height);
    }

    g.setColour(Palette::kPhosphorDim.withAlpha(0.35f));
    g.drawHorizontalLine(height - 1, 8.0f, static_cast<float>(width - 8));

    g.setColour(isCurrent ? Palette::kPhosphorBright : Palette::kIvory);
    g.setFont(makeRetroFont(12.0f, true));
    g.drawText(entry.name.toLowerCase(), 12, 5, width - 140, 18, juce::Justification::centredLeft, true);

    g.setColour(Palette::kPhosphor.withAlpha(0.85f));
    g.setFont(makeRetroFont(9.5f, true));
    g.drawText("[" + entry.category.toLowerCase() + (entry.isFactory ? "]" : " | user]"),
               width - 134, 6, 124, 16, juce::Justification::centredRight, false);

    g.setColour(Palette::kIvoryMuted);
    g.setFont(makeRetroFont(9.2f, false));
    g.drawText(entry.description.toLowerCase(), 12, 23, width - 24, 16, juce::Justification::centredLeft, true);
}

void PresetBrowserOverlay::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    if (row < 0 || row >= static_cast<int>(filteredIndices_.size()))
        return;

    const int idx = filteredIndices_[static_cast<size_t>(row)];
    if (presetManager_.loadPreset(idx))
    {
        listBox_.repaint();
        if (onPresetLoaded)
            onPresetLoaded();
    }
}

void PresetBrowserOverlay::deleteKeyPressed(int row)
{
    if (row >= 0 && row < static_cast<int>(filteredIndices_.size()))
    {
        if (presetManager_.deleteUserPreset(filteredIndices_[static_cast<size_t>(row)]))
            refreshList();
    }
}

void PresetBrowserOverlay::mouseDown(const juce::MouseEvent& e)
{
    if (!dialogBounds_.contains(e.position) && onCloseRequested)
        onCloseRequested();
}

void PresetBrowserOverlay::paint(juce::Graphics& g)
{
    // Dim backdrop over plugin rack
    g.fillAll(juce::Colour(0xc8080c0a));

    g.setColour(juce::Colour(0xee121714));
    g.fillRoundedRectangle(dialogBounds_, 6.0f);
    g.setColour(Palette::kPhosphor.withAlpha(0.8f));
    g.drawRoundedRectangle(dialogBounds_.reduced(0.5f), 6.0f, 1.3f);

    g.setColour(Palette::kPhosphorDim.withAlpha(0.6f));
    g.drawHorizontalLine(static_cast<int>(dialogBounds_.getY() + 44.0f),
                         dialogBounds_.getX() + 12.0f, dialogBounds_.getRight() - 12.0f);
}

void PresetBrowserOverlay::resized()
{
    const float w = std::min(780.0f, static_cast<float>(getWidth() - 120));
    const float h = std::min(430.0f, static_cast<float>(getHeight() - 110));
    dialogBounds_ = { (static_cast<float>(getWidth()) - w) * 0.5f,
                      (static_cast<float>(getHeight()) - h) * 0.5f,
                      w, h };

    const int dx = static_cast<int>(dialogBounds_.getX());
    const int dy = static_cast<int>(dialogBounds_.getY());
    const int dw = static_cast<int>(dialogBounds_.getWidth());
    const int dh = static_cast<int>(dialogBounds_.getHeight());

    titleLabel_.setBounds(dx + 16, dy + 10, 170, 26);
    searchBox_.setBounds(dx + 190, dy + 11, dw - 340, 24);
    deleteBtn_.setBounds(dx + dw - 138, dy + 11, 50, 24);
    closeBtn_.setBounds(dx + dw - 82, dy + 11, 66, 24);

    // Left category sidebar
    int cy = dy + 56;
    for (auto& cb : categoryButtons_)
    {
        cb->setBounds(dx + 14, cy, 134, 28);
        cy += 33;
    }

    // Right preset list
    listBox_.setBounds(dx + 162, dy + 56, dw - 178, dh - 72);
}
} // namespace cratewarmer::ui
