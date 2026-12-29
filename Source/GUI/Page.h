#pragma once
#include "Theme.h"
#include "../Core/ApplicationCore.h"

namespace kp3::gui
{
/** A main page. update() is called by the frame timer while the page is visible. */
struct Page : juce::Component
{
    explicit Page (ApplicationCore& c) : core (c) {}
    virtual void update() = 0;

    /** Rebuilds everything that depends on settings, e.g. after loading a preset. */
    virtual void reload() {}

protected:
    ApplicationCore& core;
};
}
