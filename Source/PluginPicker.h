#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include <algorithm>
#include <array>
#include <functional>
#include <vector>

// Searchable plugin picker; owned by a JUCE CallOutBox.
class GsuitePluginPicker final : public juce::Component, private juce::ListBoxModel
{
public:
    GsuitePluginPicker(const juce::Array<juce::PluginDescription>& known,
                       std::function<void(const juce::PluginDescription&)> onChoose,
                       std::function<void()> onScan,
                       std::function<void(juce::Component&)> onWaves)
        : choose(std::move(onChoose)), list("Plugins", this)
    {
        for (const auto& item : known) plugins.push_back(item);
        std::sort(plugins.begin(), plugins.end(), [](const auto& a, const auto& b)
        {
            return a.name.compareIgnoreCase(b.name) < 0;
        });
        addAndMakeVisible(search);
        addAndMakeVisible(group);
        for (int i = 0; i < (int) categories.size(); ++i)
            group.addItem(categories[i], i + 1);
        group.setSelectedId(1, juce::dontSendNotification);
        group.onChange = [this] { filter(); };
        addAndMakeVisible(list);
        addAndMakeVisible(count);
        addAndMakeVisible(scan);
        addAndMakeVisible(waves);
        scan.onClick = [this, onScan = std::move(onScan)]
        {
            if (auto* box = findParentComponentOfClass<juce::CallOutBox>()) box->dismiss();
            juce::MessageManager::callAsync(onScan);
        };
        waves.onClick = [this, onWaves = std::move(onWaves)] { onWaves(waves); };
        search.setTextToShowWhenEmpty("Escribe el nombre o fabricante...", juce::Colours::grey);
        search.onTextChange = [this] { filter(); };
        search.onReturnKey = [this] { select(); };
        list.setRowHeight(32);
        list.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff20252c));
        setSize(470, 500);
        filter();
        search.grabKeyboardFocus();
    }
    void focusSearch() { search.grabKeyboardFocus(); }
    void resized() override
    {
        search.setBounds(10, 10, getWidth() - 20, 32);
        group.setBounds(10, 49, 160, 28);
        count.setBounds(185, 49, getWidth() - 195, 28);
        scan.setBounds(10, 84, 130, 28);
        waves.setBounds(148, 84, 120, 28);
        list.setBounds(10, 120, getWidth() - 20, getHeight() - 130);
    }
private:
    int getNumRows() override { return (int) matches.size(); }
    void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (row < 0 || row >= (int) matches.size()) return;
        if (selected) g.fillAll(juce::Colour(0xff38516b));
        g.setColour(juce::Colours::white);
        g.setFont(14.0f);
        const auto& item = plugins[(size_t) matches[(size_t) row]];
        g.drawFittedText(classify(item) + juce::String::fromUTF8("  ·  ") + item.name + juce::String::fromUTF8("  ·  ") + item.manufacturerName, 8, 0,
                         width - 16, height, juce::Justification::centredLeft, 1);
    }
    void listBoxItemClicked(int row, const juce::MouseEvent&) override { list.selectRow(row); select(); }
    void filter()
    {
        matches.clear();
        const auto query = search.getText().trim();
        for (int i = 0; i < (int) plugins.size(); ++i)
        {
            const auto& item = plugins[(size_t) i];
            const bool groupMatches = group.getSelectedId() == 1
                || classify(item) == categories[group.getSelectedId() - 1];
            const bool textMatches = query.isEmpty() || item.name.containsIgnoreCase(query)
                || item.manufacturerName.containsIgnoreCase(query);
            if (groupMatches && textMatches) matches.push_back(i);
        }
        count.setText(juce::String((int) matches.size()) + " plugins encontrados",
                      juce::dontSendNotification);
        list.updateContent();
        if (!matches.empty()) list.selectRow(0);
        list.repaint();
    }
    void select()
    {
        const int row = list.getSelectedRow();
        if (picked || row < 0 || row >= (int) matches.size()) return;
        picked = true;
        const auto desc = plugins[(size_t) matches[(size_t) row]];
        choose(desc);
        if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
            box->dismiss();
    }
    static juce::String classify(const juce::PluginDescription& item)
    {
        const auto name = item.name.toLowerCase();
        auto contains = [&](std::initializer_list<const char*> parts)
        {
            for (auto part : parts)
                if (name.contains(part)) return true;
            return false;
        };
        if (contains({ "reverb", "rverb", "verb", "chamber", "plate", "room" })) return "Reverb";
        if (contains({ "delay", "echo", "slap", "h-delay" })) return "Delay";
        if (contains({ "chorus", "flanger", "phaser", "tremolo", "doubler" })) return juce::String::fromUTF8("Modulación");
        if (contains({ "equal", "eq", "pultec", "f6", "q10", "q-clone" })) return "EQ";
        if (contains({ "comp", "limit", "gate", "rvox", "de-ess", "deess",
                        "cla-2a", "cla-3a", "cla-76", "rider" })) return juce::String::fromUTF8("Dinámica");
        if (item.category.containsIgnoreCase("Dynamics")) return juce::String::fromUTF8("Dinámica");
        if (item.category.containsIgnoreCase("Reverb")) return "Reverb";
        if (item.category.containsIgnoreCase("EQ")) return "EQ";
        return "Otros";
    }
    std::array<juce::String, 7> categories { "Todos", juce::String::fromUTF8("Dinámica"), "EQ", "Reverb", "Delay", juce::String::fromUTF8("Modulación"), "Otros" };
    bool picked = false;
    std::function<void(const juce::PluginDescription&)> choose;
    std::vector<juce::PluginDescription> plugins;
    std::vector<int> matches;
    juce::TextEditor search;
    juce::ComboBox group;
    juce::Label count;
    juce::TextButton scan { "Escanear VST3" }, waves { "Waves / CLA" };
    juce::ListBox list;
};