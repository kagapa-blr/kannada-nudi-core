// SPDX-License-Identifier: AGPL-3.0-only
#include "nudi_composer.hpp"

#include <ibus.h>

#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

#include <glib.h>
#include <glib/gstdio.h>

#include <unistd.h>

// The engine of the office suite and the one of the keyboard package are built from this
// file with different names, so both can be installed at the same time.
#ifndef NUDI_ENGINE_NAME
#define NUDI_ENGINE_NAME "nudi"
#endif
#ifndef NUDI_COMPONENT_FILE
#define NUDI_COMPONENT_FILE "com.kagapa.Nudi.xml"
#endif

typedef struct _NudiEngine
{
    IBusEngine parent;
    nudi::Composer *composer;
    gboolean scroll_lock;
} NudiEngine;

typedef struct _NudiEngineClass
{
    IBusEngineClass parent_class;
} NudiEngineClass;

namespace
{

    static void nudi_engine_init(NudiEngine *engine);
    static void nudi_engine_class_init(NudiEngineClass *klass);

    G_DEFINE_TYPE(NudiEngine, nudi_engine, IBUS_TYPE_ENGINE)

    // ============================================================
    // Logging
    // ============================================================
    //
    // Use the user's XDG state directory instead of /var/log.
    //
    // This avoids requiring the engine to run as root and avoids
    // creating a world-writable /var/log directory.
    //
    // Example:
    //   ~/.local/state/kannada-nudi/2026-08-29/engine-1000.log
    //
    // ============================================================

    std::string log_path()
    {
        const char *state_home = g_get_user_state_dir();

        if (state_home == nullptr || *state_home == '\0')
        {
            return {};
        }

        const std::time_t now = std::time(nullptr);

        std::tm local_time{};
        localtime_r(&now, &local_time);

        std::ostringstream date;
        date << std::put_time(&local_time, "%Y-%m-%d");

        const std::string directory =
            std::string(state_home) +
            "/kannada-nudi/" +
            date.str();

        if (g_mkdir_with_parents(directory.c_str(), 0700) != 0)
        {
            return {};
        }

        return directory +
               "/engine-" +
               std::to_string(static_cast<unsigned long>(getuid())) +
               ".log";
    }

    void log_event(const std::string &event)
    {
        const std::string path = log_path();

        if (path.empty())
        {
            return;
        }

        std::ofstream log(path, std::ios::app);

        if (!log)
        {
            return;
        }

        const std::time_t now = std::time(nullptr);

        std::tm local_time{};
        localtime_r(&now, &local_time);

        log << std::put_time(
                   &local_time,
                   "%Y-%m-%dT%H:%M:%S%z")
            << " "
            << event
            << '\n';
    }

    // ============================================================
    // IBus component registration
    // ============================================================

    void register_component(IBusBus *bus)
    {
        if (bus == nullptr)
        {
            return;
        }

        static const char *candidates[] = {
            "/usr/share/ibus/component/" NUDI_COMPONENT_FILE,
            "/usr/local/share/ibus/component/" NUDI_COMPONENT_FILE,

            // Useful while running directly from the build directory.
            "./" NUDI_COMPONENT_FILE,

            nullptr};

        for (std::size_t i = 0; candidates[i] != nullptr; ++i)
        {

            if (!g_file_test(
                    candidates[i],
                    G_FILE_TEST_EXISTS))
            {
                continue;
            }

            IBusComponent *component =
                ibus_component_new_from_file(candidates[i]);

            if (component == nullptr)
            {
                log_event(
                    std::string("component_load_failed path=") +
                    candidates[i]);

                continue;
            }

            ibus_bus_register_component(
                bus,
                component);

            log_event(
                std::string("component_registered path=") +
                candidates[i]);

            g_object_unref(component);

            return;
        }

        g_printerr(
            "Unable to locate IBus component metadata for Nudi.\n");

        log_event("component_metadata_missing");
    }

    // ============================================================
    // Update IBus preedit
    // ============================================================

    void update_preedit(NudiEngine *engine)
    {
        if (engine == nullptr ||
            engine->composer == nullptr)
        {
            return;
        }

        const std::string &value =
            engine->composer->preedit();

        IBusText *text =
            ibus_text_new_from_string(
                value.c_str());

        const guint cursor_position =
            static_cast<guint>(
                g_utf8_strlen(
                    value.c_str(),
                    -1));

        // The text object is floating: the call takes it over. A click or a change of
        // window gives the word to the application instead of losing it.
        ibus_engine_update_preedit_text_with_mode(
            IBUS_ENGINE(engine),
            text,
            cursor_position,
            !value.empty(),
            IBUS_ENGINE_PREEDIT_COMMIT);
    }

    // ============================================================
    // Commit text to the focused application
    // ============================================================

    void commit_text(
        IBusEngine *ibus_engine,
        const std::string &value)
    {
        if (ibus_engine == nullptr ||
            value.empty())
        {
            return;
        }

        IBusText *text =
            ibus_text_new_from_string(
                value.c_str());

        ibus_engine_commit_text(
            ibus_engine,
            text);
    }

    // Gives finished text to the application and shows what is still being typed.
    void finish_word(
        NudiEngine *engine,
        const std::string &value)
    {
        commit_text(IBUS_ENGINE(engine), value);
        update_preedit(engine);
    }

    // ============================================================
    // Reset
    // ============================================================

    static void nudi_engine_reset(
        IBusEngine *ibus_engine)
    {
        NudiEngine *engine =
            reinterpret_cast<NudiEngine *>(
                ibus_engine);

        if (engine == nullptr ||
            engine->composer == nullptr)
        {
            return;
        }

        engine->composer->reset();

        update_preedit(engine);

        IBusEngineClass *parent_class =
            IBUS_ENGINE_CLASS(
                nudi_engine_parent_class);

        if (parent_class->reset != nullptr)
        {
            parent_class->reset(ibus_engine);
        }
    }

    // ============================================================
    // Process key event
    // ============================================================

    // Ctrl+Space switches between Kannada and English. IBus can use one engine for each
    // window, and the switch counts for all of them.
    bool is_kannada = true;
    bool is_switch_key_down = false; // a key that is held down must not switch again

    bool is_switch_key(guint keyval, guint state)
    {
        constexpr guint modifiers =
            IBUS_SHIFT_MASK | IBUS_CONTROL_MASK | IBUS_MOD1_MASK |
            IBUS_MOD4_MASK | IBUS_SUPER_MASK;
        return keyval == IBUS_KEY_space && (state & modifiers) == IBUS_CONTROL_MASK;
    }

    bool is_modifier_key(guint keyval)
    {
        return (keyval >= IBUS_KEY_Shift_L && keyval <= IBUS_KEY_Hyper_R) ||
               (keyval >= IBUS_KEY_ISO_Lock && keyval <= IBUS_KEY_ISO_Last_Group_Lock) ||
               keyval == IBUS_KEY_Mode_switch ||
               keyval == IBUS_KEY_Num_Lock ||
               keyval == IBUS_KEY_Scroll_Lock;
    }

    static gboolean nudi_engine_process_key_event(
        IBusEngine *ibus_engine,
        guint keyval,
        guint /* keycode */,
        guint state)
    {
        NudiEngine *engine =
            reinterpret_cast<NudiEngine *>(ibus_engine);

        if (engine->composer == nullptr)
            return FALSE;

        if ((state & IBUS_RELEASE_MASK) != 0)
        {
            if (keyval == IBUS_KEY_space)
                is_switch_key_down = false;
            return FALSE;
        }

        if (is_switch_key(keyval, state))
        {
            if (!is_switch_key_down)
            {
                finish_word(engine, engine->composer->flush());
                is_kannada = !is_kannada;
            }
            is_switch_key_down = true;
            return TRUE;
        }
        is_switch_key_down = false;

        // IBus has no reliable state for Scroll Lock, so its key is followed.
        if (keyval == IBUS_KEY_Scroll_Lock)
            engine->scroll_lock = !engine->scroll_lock;

        // Modifier and lock keys alone change nothing in the word.
        if (!is_kannada || is_modifier_key(keyval))
            return FALSE;

        nudi::Composer &composer = *engine->composer;

        const bool is_shortcut =
            (state & (IBUS_CONTROL_MASK | IBUS_SUPER_MASK | IBUS_MOD4_MASK)) != 0;

        if (!is_shortcut && !composer.empty())
        {
            if (keyval == IBUS_KEY_BackSpace)
            {
                composer.backspace();
                update_preedit(engine);
                return TRUE;
            }

            if (keyval == IBUS_KEY_Delete || keyval == IBUS_KEY_Escape)
            {
                composer.reset();
                update_preedit(engine);
                return TRUE;
            }
        }

        // The key itself still reaches the application after the word.
        if (!is_shortcut &&
            (keyval == IBUS_KEY_space ||
             keyval == IBUS_KEY_Return ||
             keyval == IBUS_KEY_KP_Enter ||
             keyval == IBUS_KEY_Tab))
        {
            finish_word(engine, composer.end_word());
            return FALSE;
        }

        // Shortcuts, cursor keys and the keypad: keep the word, then let the application act.
        if (is_shortcut || keyval <= 0x20 || keyval > 0x7e)
        {
            finish_word(engine, composer.flush());
            return FALSE;
        }

        nudi::Key key = nudi::key_from_character(static_cast<char>(keyval));
        key.shift = (state & IBUS_SHIFT_MASK) != 0;
        key.caps_lock = (state & IBUS_LOCK_MASK) != 0;
        key.scroll_lock = engine->scroll_lock;
        key.alt = (state & IBUS_MOD1_MASK) != 0;

        const nudi::Composer::Result result = composer.press(key);
        finish_word(engine, result.commit);
        return result.handled ? TRUE : FALSE;
    }

    // ============================================================
    // Focus
    // ============================================================

    // IBus has already given the word to the application (IBUS_ENGINE_PREEDIT_COMMIT).
    static void nudi_engine_focus_out(
        IBusEngine *ibus_engine)
    {
        reinterpret_cast<NudiEngine *>(ibus_engine)->composer->reset();

        IBusEngineClass *parent_class =
            IBUS_ENGINE_CLASS(nudi_engine_parent_class);

        if (parent_class->focus_out != nullptr)
            parent_class->focus_out(ibus_engine);
    }

    // ============================================================
    // Finalize engine
    // ============================================================

    static void nudi_engine_finalize(
        GObject *object)
    {
        NudiEngine *engine =
            reinterpret_cast<NudiEngine *>(
                object);

        if (engine != nullptr)
        {

            delete engine->composer;
            engine->composer = nullptr;

            log_event("engine_finalized");
        }

        G_OBJECT_CLASS(
            nudi_engine_parent_class)
            ->finalize(object);
    }

    // ============================================================
    // Engine initialization
    // ============================================================

    static void nudi_engine_init(
        NudiEngine *engine)
    {
        engine->composer =
            new nudi::Composer();

        engine->scroll_lock = FALSE;

        log_event("engine_initialized");
    }

    // ============================================================
    // Engine class initialization
    // ============================================================

    static void nudi_engine_class_init(
        NudiEngineClass *klass)
    {
        IBusEngineClass *engine_class =
            IBUS_ENGINE_CLASS(klass);

        engine_class->process_key_event =
            nudi_engine_process_key_event;

        engine_class->reset =
            nudi_engine_reset;

        engine_class->focus_out =
            nudi_engine_focus_out;

        GObjectClass *object_class =
            G_OBJECT_CLASS(klass);

        object_class->finalize =
            nudi_engine_finalize;
    }

    // ============================================================
    // Main
    // ============================================================

} // namespace

int main()
{
    log_event("engine_start");

    // ========================================================
    // Initialize IBus
    // ========================================================

    ibus_init();

    // ========================================================
    // Connect to IBus daemon
    // ========================================================

    IBusBus *bus =
        ibus_bus_new();

    if (bus == nullptr)
    {

        log_event("ibus_bus_creation_failed");

        return 1;
    }

    if (!ibus_bus_is_connected(bus))
    {

        log_event(
            "ibus_connection_failed");

        g_object_unref(bus);

        return 1;
    }

    log_event("ibus_connected");

    // ========================================================
    // Register Nudi component
    // ========================================================

    register_component(bus);

    // ========================================================
    // Create IBus engine factory
    // ========================================================

    IBusFactory *factory =
        ibus_factory_new(
            ibus_bus_get_connection(bus));

    if (factory == nullptr)
    {

        log_event(
            "factory_creation_failed");

        g_object_unref(bus);

        return 1;
    }

    // ========================================================
    // Register the engine
    // ========================================================

    ibus_factory_add_engine(
        factory,
        NUDI_ENGINE_NAME,
        nudi_engine_get_type());

    log_event(
        "engine_registered name=" NUDI_ENGINE_NAME);

    // ========================================================
    // Enter IBus main loop
    // ========================================================

    ibus_main();

    // ========================================================
    // Cleanup
    // ========================================================

    log_event("engine_shutdown");

    g_object_unref(factory);
    g_object_unref(bus);

    return 0;
}
