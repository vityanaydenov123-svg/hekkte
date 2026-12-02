#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

class KhxEditor : public juce::AudioProcessorEditor {
public:
    explicit KhxEditor(KhxProcessor&);
    void resized() override { web.setBounds(getLocalBounds()); }
private:
    KhxProcessor& proc;
    juce::WebBrowserComponent web;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KhxEditor)
};
