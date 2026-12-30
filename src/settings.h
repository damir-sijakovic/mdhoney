// Settings remembered between runs, in $XDG_CONFIG_HOME/mdhoney/settings (normally ~/.config).
#pragma once

enum class theme_mode
{
    system, // follow the desktop's light/dark preference
    light,
    dark
};

// What can be chosen in the right-click menu.
struct settings_t
{
    theme_mode theme      = theme_mode::system;
    bool       grayscale  = false;
    bool       web_images = true;
};

// Anything not saved yet has its default value.
settings_t load_settings();
void       save_settings(const settings_t& settings);
