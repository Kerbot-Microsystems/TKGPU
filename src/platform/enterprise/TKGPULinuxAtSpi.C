#include "TKGPULinuxAtSpi.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __linux__
#include <dlfcn.h>

typedef unsigned int dbus_bool_t;
typedef struct DBusConnection DBusConnection;
typedef struct DBusMessage DBusMessage;

typedef struct {
    const char *name;
    const char *message;
    unsigned int dummy1 : 1;
    unsigned int dummy2 : 1;
    unsigned int dummy3 : 1;
    unsigned int dummy4 : 1;
    unsigned int dummy5 : 1;
    void *padding1;
} tg_dbus_error;

typedef struct {
    void *dummy1, *dummy2;
    unsigned int dummy3;
    int dummy4, dummy5, dummy6, dummy7, dummy8, dummy9, dummy10, dummy11;
    int pad1;
    void *pad2, *pad3;
} tg_dbus_iter;

typedef void (*fn_dbus_error_init)(tg_dbus_error *);
typedef void (*fn_dbus_error_free)(tg_dbus_error *);
typedef DBusConnection *(*fn_dbus_bus_get)(int, tg_dbus_error *);
typedef DBusConnection *(*fn_dbus_connection_open)(const char *, tg_dbus_error *);
typedef dbus_bool_t (*fn_dbus_bus_register)(DBusConnection *, tg_dbus_error *);
typedef DBusMessage *(*fn_dbus_new_method_call)(const char *, const char *, const char *, const char *);
typedef DBusMessage *(*fn_dbus_new_signal)(const char *, const char *, const char *);
typedef DBusMessage *(*fn_dbus_send_block)(DBusConnection *, DBusMessage *, int, tg_dbus_error *);
typedef dbus_bool_t (*fn_dbus_send)(DBusConnection *, DBusMessage *, unsigned int *);
typedef void (*fn_dbus_flush)(DBusConnection *);
typedef dbus_bool_t (*fn_dbus_iter_init)(DBusMessage *, tg_dbus_iter *);
typedef void (*fn_dbus_iter_init_append)(DBusMessage *, tg_dbus_iter *);
typedef dbus_bool_t (*fn_dbus_iter_append_basic)(tg_dbus_iter *, int, const void *);
typedef int (*fn_dbus_iter_get_arg_type)(tg_dbus_iter *);
typedef void (*fn_dbus_iter_get_basic)(tg_dbus_iter *, void *);
typedef void (*fn_dbus_message_unref)(DBusMessage *);
typedef void (*fn_dbus_connection_unref)(DBusConnection *);

typedef struct {
    int inited;
    int connected;
    void *lib;
    DBusConnection *a11y_bus;
    fn_dbus_error_init error_init;
    fn_dbus_error_free error_free;
    fn_dbus_bus_get bus_get;
    fn_dbus_connection_open conn_open;
    fn_dbus_bus_register bus_register;
    fn_dbus_new_method_call new_method_call;
    fn_dbus_new_signal new_signal;
    fn_dbus_send_block send_block;
    fn_dbus_send send;
    fn_dbus_flush flush;
    fn_dbus_iter_init iter_init;
    fn_dbus_iter_init_append iter_init_append;
    fn_dbus_iter_append_basic iter_append_basic;
    fn_dbus_iter_get_arg_type iter_get_arg_type;
    fn_dbus_iter_get_basic iter_get_basic;
    fn_dbus_message_unref msg_unref;
    fn_dbus_connection_unref conn_unref;
} tg_atspi_state;

static tg_atspi_state g_atspi;

static int atspi_load_dbus(void) {
    if(g_atspi.inited) return g_atspi.connected;
    g_atspi.inited = 1;
    g_atspi.lib = dlopen("libdbus-1.so.3", RTLD_LAZY | RTLD_LOCAL);
    if(!g_atspi.lib) g_atspi.lib = dlopen("libdbus-1.so", RTLD_LAZY | RTLD_LOCAL);
    if(!g_atspi.lib) return 0;

    *(void **)&g_atspi.error_init = dlsym(g_atspi.lib, "dbus_error_init");
    *(void **)&g_atspi.error_free = dlsym(g_atspi.lib, "dbus_error_free");
    *(void **)&g_atspi.bus_get = dlsym(g_atspi.lib, "dbus_bus_get");
    *(void **)&g_atspi.conn_open = dlsym(g_atspi.lib, "dbus_connection_open");
    *(void **)&g_atspi.bus_register = dlsym(g_atspi.lib, "dbus_bus_register");
    *(void **)&g_atspi.new_method_call = dlsym(g_atspi.lib, "dbus_message_new_method_call");
    *(void **)&g_atspi.new_signal = dlsym(g_atspi.lib, "dbus_message_new_signal");
    *(void **)&g_atspi.send_block = dlsym(g_atspi.lib, "dbus_connection_send_with_reply_and_block");
    *(void **)&g_atspi.send = dlsym(g_atspi.lib, "dbus_connection_send");
    *(void **)&g_atspi.flush = dlsym(g_atspi.lib, "dbus_connection_flush");
    *(void **)&g_atspi.iter_init = dlsym(g_atspi.lib, "dbus_message_iter_init");
    *(void **)&g_atspi.iter_init_append = dlsym(g_atspi.lib, "dbus_message_iter_init_append");
    *(void **)&g_atspi.iter_append_basic = dlsym(g_atspi.lib, "dbus_message_iter_append_basic");
    *(void **)&g_atspi.iter_get_arg_type = dlsym(g_atspi.lib, "dbus_message_iter_get_arg_type");
    *(void **)&g_atspi.iter_get_basic = dlsym(g_atspi.lib, "dbus_message_iter_get_basic");
    *(void **)&g_atspi.msg_unref = dlsym(g_atspi.lib, "dbus_message_unref");
    *(void **)&g_atspi.conn_unref = dlsym(g_atspi.lib, "dbus_connection_unref");

    if(!g_atspi.error_init || !g_atspi.bus_get || !g_atspi.conn_open ||
       !g_atspi.bus_register || !g_atspi.new_method_call || !g_atspi.new_signal ||
       !g_atspi.send_block || !g_atspi.send || !g_atspi.flush ||
       !g_atspi.iter_init || !g_atspi.iter_init_append || !g_atspi.iter_append_basic ||
       !g_atspi.iter_get_arg_type || !g_atspi.iter_get_basic || !g_atspi.msg_unref) {
        return 0;
    }

    char bus_addr[512] = "";
    const char *env_addr = getenv("AT_SPI_BUS_ADDRESS");
    if(env_addr && *env_addr) {
        snprintf(bus_addr, sizeof bus_addr, "%s", env_addr);
    } else if(getenv("DBUS_SESSION_BUS_ADDRESS")) {
        tg_dbus_error err;
        g_atspi.error_init(&err);
        DBusConnection *sess = g_atspi.bus_get(0 /* DBUS_BUS_SESSION */, &err);
        if(sess) {
            DBusMessage *msg = g_atspi.new_method_call("org.a11y.Bus", "/org/a11y/bus", "org.a11y.Bus", "GetAddress");
            if(msg) {
                DBusMessage *rep = g_atspi.send_block(sess, msg, 300, &err);
                g_atspi.msg_unref(msg);
                if(rep) {
                    tg_dbus_iter it;
                    if(g_atspi.iter_init(rep, &it) && g_atspi.iter_get_arg_type(&it) == 's') {
                        const char *s = NULL;
                        g_atspi.iter_get_basic(&it, &s);
                        if(s && *s) snprintf(bus_addr, sizeof bus_addr, "%s", s);
                    }
                    g_atspi.msg_unref(rep);
                }
            }
        }
        g_atspi.error_free(&err);
    }

    if(bus_addr[0]) {
        tg_dbus_error err;
        g_atspi.error_init(&err);
        DBusConnection *bus = g_atspi.conn_open(bus_addr, &err);
        if(bus && g_atspi.bus_register(bus, &err)) {
            g_atspi.a11y_bus = bus;
            g_atspi.connected = 1;
        } else if(bus && g_atspi.conn_unref) {
            g_atspi.conn_unref(bus);
        }
        g_atspi.error_free(&err);
    }
    return g_atspi.connected;
}

const char *tg_atspi_status(void) {
    return atspi_load_dbus() ? "at-spi2-dbus" : "at-spi-metadata";
}

int tg_atspi_announce(const char *text) {
    if(!text) return 0;
    if(atspi_load_dbus() && g_atspi.a11y_bus) {
        DBusMessage *sig = g_atspi.new_signal(
            "/org/a11y/atspi/accessible/root",
            "org.a11y.atspi.Event.Object",
            "Announcement");
        if(sig) {
            tg_dbus_iter it;
            g_atspi.iter_init_append(sig, &it);
            const char *detail = text;
            int politeness = 0; /* polite */
            g_atspi.iter_append_basic(&it, 's', &detail);
            g_atspi.iter_append_basic(&it, 'i', &politeness);
            g_atspi.send(g_atspi.a11y_bus, sig, NULL);
            g_atspi.flush(g_atspi.a11y_bus);
            g_atspi.msg_unref(sig);
        }
    }
    return 1;
}
#else
const char *tg_atspi_status(void) { return "metadata-only"; }
int tg_atspi_announce(const char *text) { return text ? 1 : 0; }
#endif
