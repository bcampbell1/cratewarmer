#include "ui/PresetBrowserOverlay.h"
#include "ui/CratewarmerLookAndFeel.h"

namespace cratewarmer::ui
{
PresetBrowserOverlay::PresetBrowserOverlay(PresetManager& presetManager)
    : presetManager_(presetManager)
{
    titleLabel_.setFont(makeRetroFont(12.5f, true));
    titleLabel_.setColour(juce::Label::textColourId, Palette::kWordmarkLight);
    addAndMakeVisible(titleLabel_);

    searchBox_.setFont(makeRetroFont(10.5f, false));
    searchBox_.setColour(juce::TextEditor::backgroundColourId, Palette::kLcdBoxBg);
    searchBox_.setColour(juce::TextEditor::textColourId, Palette::kTeal);
    searchBox_.setColour(juce::TextEditor::outlineColourId, Palette::kLcdBorder);
    searchBox_.setColour(juce::TextEditor::focusedOutlineColourId, Palette::kTeal);
    searchBox_.setTextToShowWhenEmpty("search presets...", Palette::kTealMuted.withAlpha(0.65f));
    searchBox_.onTextChange = [this] { refreshList(); };
    addAndMakeVisible(searchBox_);

    deleteBtn_.setComponentID("dangerKey");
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

    closeBtn_.setComponentID("darkKey");
    closeBtn_.onClick = [this] {
        if (onCloseRequested)
            onCloseRequested();
    };
    addAndMakeVisible(closeBtn_);

    for (const auto& cat : presetManager_.getCategories())
    {
        auto btn = std::make_unique<juce::TextButton>(cat.toLowerCase());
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
    listBox_.setColour(juce::ListBox::backgroundColourId, Palette::kLcdEdge);
    listBox_.setColour(juce::ListBox::outlineColourId, Palette::kLcdBorder);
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

    if (isCurrent)
    {
        g.setColour(Palette::kTeal.withAlpha(0.18f));
        g.fillRect(0, 0, width, height);
        g.setColour(Palette::kCrimsonBright);
        g.fillRect(0, 0, 3, height);
    }
    else if (selected)
    {
        g.setColour(Palette::kTeal.withAlpha(0.10f));
        g.fillRect(0, 0, width, height);
    }

    g.setColour(Palette::kLcdGrid.withAlpha(0.75f));
    g.drawHorizontalLine(height - 1, 8.0f, static_cast<float>(width - 8));

    g.setColour(isCurrent ? Palette::kTeal : Palette::kTealBright);
    g.setFont(makeRetroFont(11.4f, true));
    g.drawText(entry.name.toLowerCase(), 12, 5, width - 160, 17, juce::Justification::centredLeft, true);

    g.setColour(entry.isFactory ? Palette::kAmber : Palette::kCrimsonBright);
    g.setFont(makeRetroFont(8.8f, true));
    g.drawText("[" + entry.category.toLowerCase() + (entry.isFactory ? "]" : " | user]"),
               width - 154, 6, 144, 15, juce::Justification::centredRight, false);

    g.setColour(Palette::kTealMuted);
    g.setFont(makeRetroFont(8.8f, false));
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
    // Calm dark slate scrim over plugin rack
    g.fillAll(juce::Colour(0xa816191b));

    drawMpcPanel(g, dialogBounds_, 5.0f, false);

    // Dark charcoal MPC header band with 2px Akai crimson accent stripe
    const auto headerRect = dialogBounds_.withHeight(44.0f);
    drawDarkBand(g, headerRect, 5.0f, true);
}

void PresetBrowserOverlay::resized()
{
    const float w = std::min(820.0f, static_cast<float>(getWidth() - 100));
    const float h = std::min(462.0f, static_cast<float>(getHeight() - 90));
    dialogBounds_ = { (static_cast<float>(getWidth()) - w) * 0.5f,
                      (static_cast<float>(getHeight()) - h) * 0.5f,
                      w, h };

    const int dx = static_cast<int>(dialogBounds_.getX());
    const int dy = static_cast<int>(dialogBounds_.getY());
    const int dw = static_cast<int>(dialogBounds_.getWidth());
    const int dh = static_cast<int>(dialogBounds_.getHeight());

    titleLabel_.setBounds(dx + 16, dy + 9, 152, 24);
    searchBox_.setBounds(dx + 174, dy + 9, dw - 324, 24);
    deleteBtn_.setBounds(dx + dw - 140, dy + 9, 52, 24);
    closeBtn_.setBounds(dx + dw - 82, dy + 9, 66, 24);

    // Left category sidebar — cleanly fits all categories with zero overflow
    const int availH = dh - 64;
    const int count = std::max(1, static_cast<int>(categoryButtons_.size()));
    const int gap = 4;
    const int btnH = std::min(28, (availH - gap * (count - 1)) / count);
    int cy = dy + 54;
    for (auto& cb : categoryButtons_)
    {
        cb->setBounds(dx + 14, cy, 142, btnH);
        cy += btnH + gap;
    }

    // Right preset list LCD
    listBox_.setBounds(dx + 168, dy + 54, dw - 182, dh - 68);
}
} // namespace cratewarmer::ui
