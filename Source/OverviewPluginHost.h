#pragma once
#include <juce_gui_extra/juce_gui_extra.h>

#if JUCE_MAC
// The JUCE transform scales the painted editor. Cocoa child views also need
// their own logical coordinate space preserved, including hit testing.
void fitMacPluginViews(juce::Component&, juce::ComponentPeer&, bool apply);

class OverviewPluginHost final : public juce::Component, private juce::ComponentListener,
                                 private juce::AsyncUpdater
{
public:
    explicit OverviewPluginHost(const juce::String& name) : juce::Component(name) {}
    ~OverviewPluginHost() override { setViewedComponent(nullptr); }

    void setViewedComponent(juce::Component* next, bool = true)
    {
        cancelPendingUpdate();
        if (editor) editor->removeComponentListener(this);
        editor.reset(next);
        if (editor)
        {
            editor->addComponentListener(this);
            addAndMakeVisible(*editor);
            fit();
            triggerAsyncUpdate(); // Some VST3s attach or resize their NSView after becoming visible.
        }
    }
    juce::Component* getViewedComponent() const { return editor.get(); }
    void setScrollBarsShown(bool, bool) {}
    void resized() override { fit(); triggerAsyncUpdate(); }

private:
    void componentMovedOrResized(juce::Component&, bool, bool resized) override
    {
        if (resized && !fitting) triggerAsyncUpdate();
    }
    void handleAsyncUpdate() override { fit(); }

    void fit()
    {
        if (fitting || !editor || getWidth() < 1 || getHeight() < 1) return;
        const juce::ScopedValueSetter<bool> guard(fitting, true);
        auto* peer = getPeer();
        if (peer) fitMacPluginViews(*editor, *peer, false);

        const auto w = (float) juce::jmax(1, editor->getWidth());
        const auto h = (float) juce::jmax(1, editor->getHeight());
        // Leave a small inset; Cocoa/JUCE rounds transformed component bounds
        // outwards to integral pixels at some window sizes.
        const float scale = juce::jmin(1.0f,
            (float) juce::jmax(1, getWidth() - 4) / w,
            (float) juce::jmax(1, getHeight() - 4) / h);
        editor->setTopLeftPosition(0, 0);
        editor->setTransform(juce::AffineTransform::scale(scale)
            .translated(((float) getWidth() - w * scale) * 0.5f,
                        ((float) getHeight() - h * scale) * 0.5f));

        if (peer) fitMacPluginViews(*editor, *peer, true);
    }

    std::unique_ptr<juce::Component> editor;
    bool fitting = false;
};
#else
using OverviewPluginHost = juce::Viewport;
#endif
