// The desktop's light/dark preference, from the XDG desktop portal over D-Bus.
#pragma once

struct DBusConnection;

class system_theme
{
  public:
    system_theme() = default;
    ~system_theme();
    system_theme(const system_theme&)            = delete;
    system_theme& operator=(const system_theme&) = delete;

    // Asks for the preference and waits briefly for the answer. A later answer is picked up by poll().
    void start();
    // Handles waiting messages, without blocking. Returns true if the preference changed.
    bool poll();
    // False if the desktop has no preference or can't be asked.
    bool dark() const { return m_dark; }

  private:
    void read_messages();

    DBusConnection* m_bus    = nullptr;
    unsigned        m_serial = 0; // of our question, until it is answered
    bool            m_dark   = false;
};
