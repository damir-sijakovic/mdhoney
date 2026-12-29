#include "system_theme.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string>

#include <dbus/dbus.h>
#include <unistd.h>

namespace
{
const char* PORTAL    = "org.freedesktop.portal.Desktop";
const char* PATH      = "/org/freedesktop/portal/desktop";
const char* INTERFACE = "org.freedesktop.portal.Settings";
const char* NAMESPACE = "org.freedesktop.appearance";
const char* KEY       = "color-scheme";
const int   WAIT_MS   = 250;

// Reads the colour scheme (1 = prefer dark), which can be wrapped in more than one variant.
bool read_scheme(DBusMessageIter it, bool& dark)
{
    while(dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_VARIANT)
    {
        DBusMessageIter inner;
        dbus_message_iter_recurse(&it, &inner);
        it = inner;
    }
    if(dbus_message_iter_get_arg_type(&it) != DBUS_TYPE_UINT32)
    {
        return false;
    }
    dbus_uint32_t value = 0;
    dbus_message_iter_get_basic(&it, &value);
    dark = value == 1;
    return true;
}

// Without a running session bus, libdbus would try to start one. Don't let it.
bool have_session_bus()
{
    const char* address = getenv("DBUS_SESSION_BUS_ADDRESS");
    if(address && *address)
    {
        return true;
    }
    const char* runtime = getenv("XDG_RUNTIME_DIR");
    return runtime && *runtime && access((std::string(runtime) + "/bus").c_str(), F_OK) == 0;
}
} // namespace

system_theme::~system_theme()
{
    if(m_bus)
    {
        dbus_connection_close(m_bus);
        dbus_connection_unref(m_bus);
    }
}

void system_theme::start()
{
    if(m_bus || !have_session_bus())
    {
        return;
    }
    m_bus = dbus_bus_get_private(DBUS_BUS_SESSION, nullptr);
    if(!m_bus)
    {
        return;
    }
    dbus_connection_set_exit_on_disconnect(m_bus, FALSE);

    // Subscribe first, so a change can't slip in between the question and the answer.
    std::string rule = std::string("type='signal',sender='") + PORTAL + "',path='" + PATH + "',interface='" + INTERFACE +
                       "',member='SettingChanged',arg0='" + NAMESPACE + "'";
    dbus_bus_add_match(m_bus, rule.c_str(), nullptr);

    // "Read" is deprecated in favour of "ReadOne", but it works with old and new portals.
    DBusMessage* call = dbus_message_new_method_call(PORTAL, PATH, INTERFACE, "Read");
    if(!call)
    {
        return;
    }
    dbus_message_append_args(call, DBUS_TYPE_STRING, &NAMESPACE, DBUS_TYPE_STRING, &KEY, DBUS_TYPE_INVALID);
    dbus_uint32_t serial = 0;
    if(dbus_connection_send(m_bus, call, &serial))
    {
        m_serial = serial;
    }
    dbus_message_unref(call);

    using clock   = std::chrono::steady_clock;
    auto deadline = clock::now() + std::chrono::milliseconds(WAIT_MS);
    while(m_serial != 0 && clock::now() < deadline && dbus_connection_read_write(m_bus, 20))
    {
        read_messages();
    }
}

void system_theme::read_messages()
{
    while(DBusMessage* message = dbus_connection_pop_message(m_bus))
    {
        DBusMessageIter it;
        bool            has_args = dbus_message_iter_init(message, &it);
        if(m_serial != 0 && dbus_message_get_reply_serial(message) == m_serial)
        {
            m_serial = 0;
            if(has_args && dbus_message_get_type(message) == DBUS_MESSAGE_TYPE_METHOD_RETURN)
            {
                read_scheme(it, m_dark);
            }
        } else if(has_args && dbus_message_is_signal(message, INTERFACE, "SettingChanged"))
        {
            const char *space = "", *key = "";
            if(dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_STRING)
            {
                dbus_message_iter_get_basic(&it, &space);
                dbus_message_iter_next(&it);
            }
            if(dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_STRING)
            {
                dbus_message_iter_get_basic(&it, &key);
                dbus_message_iter_next(&it);
            }
            if(strcmp(space, NAMESPACE) == 0 && strcmp(key, KEY) == 0)
            {
                read_scheme(it, m_dark);
            }
        }
        dbus_message_unref(message);
    }
}

bool system_theme::poll()
{
    if(!m_bus)
    {
        return false;
    }
    bool before = m_dark;
    dbus_connection_read_write(m_bus, 0);
    read_messages();
    return m_dark != before;
}
