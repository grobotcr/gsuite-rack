#include "OverviewPluginHost.h"
#import <AppKit/AppKit.h>

void fitMacPluginViews(juce::Component& component, juce::ComponentPeer& peer, bool apply)
{
    if (auto* native = dynamic_cast<juce::NSViewComponent*>(&component))
    {
        if (auto* view = static_cast<NSView*>(native->getView()))
        {
            // Keep the VST3's NSView children in the plugin's original
            // coordinate space when its displayed frame is scaled.
            [view setAutoresizesSubviews:NO];
            if (apply)
            {
                const auto area = peer.getAreaCoveredBy(*native);
                const auto frame = NSMakeRect(area.getX(), area.getY(), area.getWidth(), area.getHeight());
                const auto size = NSMakeSize(native->getWidth(), native->getHeight());
                if (!NSEqualRects([view frame], frame)) [view setFrame:frame];
                if (!NSEqualSizes([view bounds].size, size)) [view setBoundsSize:size];
            }
        }
        return;
    }
    for (auto* child : component.getChildren())
        fitMacPluginViews(*child, peer, apply);
}
