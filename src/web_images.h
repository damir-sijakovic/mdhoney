// Downloads images from the web in the background, using the curl program, into a private folder
// in /tmp (or $TMPDIR) that is deleted at the end. Does nothing until it is enabled.
#pragma once

#include <map>
#include <string>

#include <sys/types.h>

class web_images
{
  public:
    enum class state
    {
        off,     // downloading is not enabled
        loading, // waiting or downloading
        ready,   // downloaded
        failed,  // could not be downloaded
        unusable // downloaded, but not a picture we can show
    };

    web_images() = default;
    ~web_images();
    web_images(const web_images&)            = delete;
    web_images& operator=(const web_images&) = delete;

    static bool is_web(const std::string& url);

    void enable(bool on); // turning it off stops the downloads and deletes the images
    bool enabled() const { return m_enabled; }

    // Starts a download if needed. When ready, path is the image file.
    state request(const std::string& url, std::string& path);
    // Handles finished downloads, without blocking. Returns true if there were any.
    bool poll();
    bool busy() const;
    // The file turned out not to be a usable image.
    void reject(const std::string& url);
    // Lets failed downloads be tried again.
    void forget_failed();

  private:
    struct item_t
    {
        state       st = state::loading;
        std::string file;
        pid_t       pid  = -1; // curl
        int         pipe = -1; // its report; closed when it exits
        std::string report;
    };

    bool start(const std::string& url, item_t& item);
    void start_waiting();
    void finish(item_t& item);
    void clear();

    bool                          m_enabled = false;
    std::string                   m_dir; // empty until the first download
    int                           m_count = 0; // files so far, for their names
    std::map<std::string, item_t> m_items;
};
