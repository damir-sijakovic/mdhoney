#include "settings.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

#include <sys/stat.h>
#include <unistd.h>

namespace
{
// Empty if there is no home directory to put it in.
std::string config_dir()
{
    const char* xdg = getenv("XDG_CONFIG_HOME");
    if(xdg && xdg[0] == '/')
    {
        return xdg;
    }
    const char* home = getenv("HOME");
    return home && *home ? std::string(home) + "/.config" : "";
}
} // namespace

settings_t load_settings()
{
    settings_t    settings;
    std::ifstream f(config_dir() + "/mdhoney/settings");
    std::string   line;
    while(std::getline(f, line))
    {
        if(line == "theme=light")
        {
            settings.theme = theme_mode::light;
        } else if(line == "theme=dark")
        {
            settings.theme = theme_mode::dark;
        } else if(line == "grayscale=yes")
        {
            settings.grayscale = true;
        } else if(line == "web_images=no")
        {
            settings.web_images = false;
        }
    }
    return settings;
}

void save_settings(const settings_t& settings)
{
    std::string base = config_dir();
    if(base.empty())
    {
        return;
    }
    std::string dir  = base + "/mdhoney";
    std::string path = dir + "/settings";
    std::string temp = path + "." + std::to_string(getpid());
    mkdir(base.c_str(), 0700);
    mkdir(dir.c_str(), 0700);

    // Written to a temporary file first, so a crash or full disk can't leave half a file.
    const char* name = settings.theme == theme_mode::light  ? "light"
                       : settings.theme == theme_mode::dark ? "dark"
                                                            : "system";
    std::ofstream f(temp);
    f << "theme=" << name << "\n";
    f << "grayscale=" << (settings.grayscale ? "yes" : "no") << "\n";
    f << "web_images=" << (settings.web_images ? "yes" : "no") << "\n";
    f.close();
    if(!f || rename(temp.c_str(), path.c_str()) != 0)
    {
        fprintf(stderr, "mdhoney: cannot save settings to %s: %s\n", path.c_str(), strerror(errno));
        unlink(temp.c_str());
    }
}
