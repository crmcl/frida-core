#include "yszint-core.h"

#include <gum/gum.h>
#if defined (HAVE_GIOAPPLE)
# include <gioapple.h>
#elif defined (HAVE_GIOOPENSSL)
# include <gioopenssl.h>
#endif

static YszintRuntime runtime;
static GThread * main_thread;
static GMainLoop * main_loop;
static GMainContext * main_context;

#ifndef HAVE_EMBEDDED_ASSETS
extern void _yszint_init_asset_paths (void);
extern void _yszint_deinit_asset_paths (void);
#endif

static gpointer run_main_loop (gpointer data);
static gboolean dummy_callback (gpointer data);
static gboolean stop_main_loop (gpointer data);

void
yszint_init (void)
{
  yszint_init_with_runtime (YSZINT_RUNTIME_OTHER);
}

void
yszint_init_with_runtime (YszintRuntime rt)
{
  static gsize yszint_initialized = FALSE;

#ifdef HAVE_YSZINT_GLIB
  g_thread_set_garbage_handler (yszint_on_pending_garbage, NULL);
  glib_init ();
#endif

  if (g_once_init_enter (&yszint_initialized))
  {
    runtime = rt;

#ifdef HAVE_YSZINT_GLIB
    gio_init ();
#endif
    gum_init ();
#ifndef HAVE_EMBEDDED_ASSETS
    _yszint_init_asset_paths ();
#endif
    yszint_error_quark (); /* Initialize early so GDBus will pick it up */

#if defined (HAVE_GIOAPPLE)
    g_io_module_apple_register ();
#elif defined (HAVE_GIOOPENSSL)
    g_io_module_openssl_register ();
#endif

    if (runtime == YSZINT_RUNTIME_OTHER)
    {
      main_context = g_main_context_ref (g_main_context_default ());
      main_loop = g_main_loop_new (main_context, FALSE);
      main_thread = g_thread_new ("yszint-main-loop", run_main_loop, NULL);
    }

    g_once_init_leave (&yszint_initialized, TRUE);
  }
}

void
yszint_unref (gpointer obj)
{
  if (runtime == YSZINT_RUNTIME_GLIB)
  {
    g_object_unref (obj);
  }
  else if (runtime == YSZINT_RUNTIME_OTHER)
  {
    GSource * source;

    source = g_idle_source_new ();
    g_source_set_priority (source, G_PRIORITY_HIGH);
    g_source_set_callback (source, dummy_callback, obj, g_object_unref);
    g_source_attach (source, main_context);
    g_source_unref (source);
  }
}

void
yszint_shutdown (void)
{
  if (runtime == YSZINT_RUNTIME_OTHER)
  {
    GSource * source;

    g_assert (main_loop != NULL);

    source = g_idle_source_new ();
    g_source_set_priority (source, G_PRIORITY_LOW);
    g_source_set_callback (source, stop_main_loop, NULL, NULL);
    g_source_attach (source, main_context);
    g_source_unref (source);

    g_thread_join (main_thread);
    main_thread = NULL;
  }
}

void
yszint_deinit (void)
{
  if (runtime == YSZINT_RUNTIME_OTHER)
  {
    g_assert (main_loop != NULL);

    if (main_thread != NULL)
      yszint_shutdown ();

    g_main_loop_unref (main_loop);
    main_loop = NULL;
    g_main_context_unref (main_context);
    main_context = NULL;
  }

  yszint_invalidate_dbus_context ();

  gum_shutdown ();
#ifdef HAVE_YSZINT_GLIB
  gio_shutdown ();
  glib_shutdown ();
#endif

#ifndef HAVE_EMBEDDED_ASSETS
  _yszint_deinit_asset_paths ();
#endif

  gum_deinit ();
#ifdef HAVE_YSZINT_GLIB
  gio_deinit ();
  glib_deinit ();
#endif
}

GMainContext *
yszint_get_main_context (void)
{
  if (runtime == YSZINT_RUNTIME_GLIB)
    return g_main_context_get_thread_default ();
  else if (runtime == YSZINT_RUNTIME_OTHER)
    return main_context;
  else
    g_assert_not_reached ();
}

void
yszint_version (guint * major, guint * minor, guint * micro, guint * nano)
{
  if (major != NULL)
    *major = YSZINT_MAJOR_VERSION;

  if (minor != NULL)
    *minor = YSZINT_MINOR_VERSION;

  if (micro != NULL)
    *micro = YSZINT_MICRO_VERSION;

  if (nano != NULL)
    *nano = YSZINT_NANO_VERSION;
}

const gchar *
yszint_version_string (void)
{
  return YSZINT_VERSION;
}

static gpointer
run_main_loop (gpointer data)
{
  (void) data;

  g_main_context_push_thread_default (main_context);
  g_main_loop_run (main_loop);
  g_main_context_pop_thread_default (main_context);

  return NULL;
}

static gboolean
dummy_callback (gpointer data)
{
  (void) data;

  return FALSE;
}

static gboolean
stop_main_loop (gpointer data)
{
  (void) data;

  g_main_loop_quit (main_loop);

  return FALSE;
}
