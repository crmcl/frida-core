#include "yszint-helper-backend.h"

#include <windows.h>

#define YSZINT_WAIT_HANDLE_SOURCE(s) ((YszintWaitHandleSource *) (s))

typedef struct _YszintWaitHandleSource YszintWaitHandleSource;

struct _YszintWaitHandleSource
{
  GSource source;

  HANDLE handle;
  gboolean owns_handle;
  GPollFD handle_poll_fd;
};

static void yszint_wait_handle_source_finalize (GSource * source);

static gboolean yszint_wait_handle_source_prepare (GSource * source,
    gint * timeout);
static gboolean yszint_wait_handle_source_check (GSource * source);
static gboolean yszint_wait_handle_source_dispatch (GSource * source,
    GSourceFunc callback, gpointer user_data);

static GSourceFuncs yszint_wait_handle_source_funcs = {
  yszint_wait_handle_source_prepare,
  yszint_wait_handle_source_check,
  yszint_wait_handle_source_dispatch,
  yszint_wait_handle_source_finalize
};

GSource *
yszint_wait_handle_source_create (void * handle, gboolean owns_handle)
{
  GSource * source;
  GPollFD * pfd;
  YszintWaitHandleSource * whsrc;

  source = g_source_new (&yszint_wait_handle_source_funcs,
      sizeof (YszintWaitHandleSource));
  whsrc = YSZINT_WAIT_HANDLE_SOURCE (source);
  whsrc->handle = handle;
  whsrc->owns_handle = owns_handle;

  pfd = &YSZINT_WAIT_HANDLE_SOURCE (source)->handle_poll_fd;
#if GLIB_SIZEOF_VOID_P == 8
  pfd->fd = (gint64) handle;
#else
  pfd->fd = (gint) handle;
#endif
  pfd->events = G_IO_IN | G_IO_OUT | G_IO_HUP | G_IO_ERR;
  pfd->revents = 0;
  g_source_add_poll (source, pfd);

  return source;
}

static void
yszint_wait_handle_source_finalize (GSource * source)
{
  YszintWaitHandleSource * self = YSZINT_WAIT_HANDLE_SOURCE (source);

  if (self->owns_handle)
    CloseHandle (self->handle);
}

static gboolean
yszint_wait_handle_source_prepare (GSource * source, gint * timeout)
{
  YszintWaitHandleSource * self = YSZINT_WAIT_HANDLE_SOURCE (source);

  *timeout = -1;

  return WaitForSingleObject (self->handle, 0) == WAIT_OBJECT_0;
}

static gboolean
yszint_wait_handle_source_check (GSource * source)
{
  YszintWaitHandleSource * self = YSZINT_WAIT_HANDLE_SOURCE (source);

  return WaitForSingleObject (self->handle, 0) == WAIT_OBJECT_0;
}

static gboolean
yszint_wait_handle_source_dispatch (GSource * source, GSourceFunc callback,
    gpointer user_data)
{
  g_assert (WaitForSingleObject (YSZINT_WAIT_HANDLE_SOURCE (source)->handle, 0) == WAIT_OBJECT_0);

  return callback (user_data);
}
