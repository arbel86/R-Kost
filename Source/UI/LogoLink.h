// R-Kost — clickable R-Bell logo + "Plugin By R-Bell" (opens the SoundCloud page).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

class LogoLink final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LogoLink (juce::Image logoImage, juce::String linkUrl)
        : logo (std::move (logoImage)), url (std::move (linkUrl))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("R-Bell on SoundCloud");
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto textArea = r.removeFromBottom (18.0f);
        g.setOpacity (hover ? 1.0f : 0.82f);
        g.drawImage (logo, r.reduced (2.0f), juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
        g.setColour (hover ? theme::lime : theme::textDim);
        g.setFont (theme::font (11.0f, true));
        g.drawText ("Plugin By R-Bell", textArea, juce::Justification::centred);
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true;  repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition()))
            juce::URL (url).launchInDefaultBrowser();
    }

private:
    juce::Image logo;
    juce::String url;
    bool hover = false;
};
