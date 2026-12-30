#include "web_images.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include <fcntl.h>
#include <spawn.h>
#include <sys/stat.h>
#include <unistd.h>

extern char** environ;

namespace
{
const int   MAX_DOWNLOADS = 4;
const off_t MAX_BYTES     = 20 * 1024 * 1024;
} // namespace

web_images::~web_images()
{
    clear();
}

bool web_images::is_web(const std::string& url)
{
    return url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0;
}

void web_images::enable(bool on)
{
    m_enabled = on;
    if(!on)
    {
        clear();
    }
}

void web_images::clear()
{
    for(auto& it : m_items)
    {
        item_t& item = it.second;
        if(item.pipe >= 0)
        {
            kill(item.pid, SIGKILL); // at once, so it can't write a file after this
            char end;
            while(read(item.pipe, &end, 1) > 0 || errno == EAGAIN || errno == EINTR) // until it is gone
            {
                errno = 0;
                usleep(1000);
            }
            close(item.pipe);
        }
        unlink(item.file.c_str());
    }
    m_items.clear();
    if(!m_dir.empty())
    {
        rmdir(m_dir.c_str());
        m_dir.clear();
    }
}

web_images::state web_images::request(const std::string& url, std::string& path)
{
    if(!m_enabled)
    {
        return state::off;
    }
    auto it = m_items.find(url);
    if(it == m_items.end())
    {
        if(m_dir.empty())
        {
            const char* tmp  = getenv("TMPDIR");
            std::string name = std::string(tmp && tmp[0] == '/' ? tmp : "/tmp") + "/mdhoney-XXXXXX";
            if(mkdtemp(&name[0])) // only this user can open it
            {
                m_dir = name;
            }
        }
        item_t item;
        item.file = m_dir + "/" + std::to_string(++m_count);
        if(m_dir.empty())
        {
            item.st = state::failed;
        }
        it = m_items.emplace(url, item).first;
        start_waiting();
    }
    path = it->second.file;
    return it->second.st;
}

void web_images::start_waiting()
{
    int running = 0;
    for(auto& it : m_items)
    {
        running += it.second.pipe >= 0;
    }
    for(auto& it : m_items)
    {
        if(running >= MAX_DOWNLOADS)
        {
            break;
        }
        if(it.second.st == state::loading && it.second.pipe < 0)
        {
            if(start(it.first, it.second))
            {
                running++;
            } else
            {
                it.second.st = state::failed;
            }
        }
    }
}

bool web_images::start(const std::string& url, item_t& item)
{
    int fd[2];
    if(pipe2(fd, O_CLOEXEC) != 0)
    {
        return false;
    }
    std::string size = std::to_string(MAX_BYTES);

    // Started directly, not through a shell, so characters in the URL can't run commands.
    // "-q" skips the user's .curlrc, "--globoff" takes the URL literally.
    std::vector<const char*> argv = {"curl", "-q", "--silent", "--fail", "--globoff", "--location", "--max-redirs", "5",
                                     "--proto", "=http,https", "--proto-redir", "=http,https", "--connect-timeout",
                                     "10", "--max-time", "30", "--max-filesize", size.c_str(), "--user-agent",
                                     "mdhoney", "--write-out", "%{http_code}", "--output", item.file.c_str(), "--url",
                                     url.c_str(), nullptr};

    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2(&files, fd[1], 1);
    int error = posix_spawnp(&item.pid, "curl", &files, nullptr, const_cast<char* const*>(argv.data()), environ);
    posix_spawn_file_actions_destroy(&files);
    close(fd[1]);
    if(error != 0)
    {
        close(fd[0]);
        static bool told = false;
        if(!told)
        {
            told = true;
            fprintf(stderr, "mdhoney: web images need the curl program\n");
        }
        return false;
    }
    fcntl(fd[0], F_SETFL, O_NONBLOCK);
    item.pipe = fd[0];
    item.report.clear();
    return true;
}

bool web_images::poll()
{
    bool changed = false;
    for(auto& it : m_items)
    {
        item_t& item = it.second;
        while(item.pipe >= 0)
        {
            char    buffer[64];
            ssize_t n = read(item.pipe, buffer, sizeof(buffer));
            if(n > 0)
            {
                item.report.append(buffer, static_cast<size_t>(n));
            } else if(n < 0 && errno == EINTR)
            {
                continue;
            } else if(n < 0 && errno == EAGAIN)
            {
                break;
            } else
            {
                finish(item);
                changed = true;
            }
        }
    }
    if(changed)
    {
        start_waiting();
    }
    return changed;
}

// curl has exited.
void web_images::finish(item_t& item)
{
    close(item.pipe);
    item.pipe = -1;
    struct stat st;
    bool ok = item.report == "200" && stat(item.file.c_str(), &st) == 0 && st.st_size > 0 && st.st_size <= MAX_BYTES;
    if(!ok)
    {
        unlink(item.file.c_str());
    }
    item.st = ok ? state::ready : state::failed;
}

bool web_images::busy() const
{
    for(auto& it : m_items)
    {
        if(it.second.st == state::loading)
        {
            return true;
        }
    }
    return false;
}

void web_images::reject(const std::string& url)
{
    auto it = m_items.find(url);
    if(it != m_items.end())
    {
        it->second.st = state::unusable;
        unlink(it->second.file.c_str());
    }
}

void web_images::forget_failed()
{
    for(auto it = m_items.begin(); it != m_items.end();)
    {
        it = it->second.st == state::failed || it->second.st == state::unusable ? m_items.erase(it) : std::next(it);
    }
}
