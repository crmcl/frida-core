#include "yszint-core.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/procfs.h>

typedef struct _YszintEnumerateProcessesOperation YszintEnumerateProcessesOperation;

struct _YszintEnumerateProcessesOperation
{
  YszintScope scope;
  GArray * result;
};

static void yszint_collect_process_info (guint pid, YszintEnumerateProcessesOperation * op);

void
yszint_system_get_frontmost_application (YszintFrontmostQueryOptions * options, YszintHostApplicationInfo * result, GError ** error)
{
  g_set_error (error,
      YSZINT_ERROR,
      YSZINT_ERROR_NOT_SUPPORTED,
      "Not implemented");
}

YszintHostApplicationInfo *
yszint_system_enumerate_applications (YszintApplicationQueryOptions * options, int * result_length)
{
  *result_length = 0;

  return NULL;
}

YszintHostProcessInfo *
yszint_system_enumerate_processes (YszintProcessQueryOptions * options, int * result_length)
{
  YszintEnumerateProcessesOperation op;

  op.scope = yszint_process_query_options_get_scope (options);
  op.result = g_array_new (FALSE, FALSE, sizeof (YszintHostProcessInfo));

  if (yszint_process_query_options_has_selected_pids (options))
  {
    yszint_process_query_options_enumerate_selected_pids (options, (GFunc) yszint_collect_process_info, &op);
  }
  else
  {
    GDir * proc_dir;
    const gchar * proc_name;

    proc_dir = g_dir_open ("/proc", 0, NULL);

    while ((proc_name = g_dir_read_name (proc_dir)) != NULL)
    {
      guint pid;
      gchar * end;

      pid = strtoul (proc_name, &end, 10);
      if (*end == '\0')
        yszint_collect_process_info (pid, &op);
    }

    g_dir_close (proc_dir);
  }

  *result_length = op.result->len;

  return (YszintHostProcessInfo *) g_array_free (op.result, FALSE);
}

static void
yszint_collect_process_info (guint pid, YszintEnumerateProcessesOperation * op)
{
  YszintHostProcessInfo info = { 0, };
  gchar * as_path;
  gint fd;
  static struct
  {
    procfs_debuginfo info;
    char buff[PATH_MAX];
  } procfs_name;

  as_path = g_strdup_printf ("/proc/%u/as", pid);

  fd = open (as_path, O_RDONLY);
  if (fd == -1)
    goto beach;

  if (devctl (fd, DCMD_PROC_MAPDEBUG_BASE, &procfs_name, sizeof (procfs_name), 0) != EOK)
    goto beach;

  info.pid = pid;
  info.name = g_path_get_basename (procfs_name.info.path);

  info.parameters = yszint_make_parameters_dict ();

  if (op->scope != YSZINT_SCOPE_MINIMAL)
  {
    g_hash_table_insert (info.parameters, g_strdup ("path"), g_variant_ref_sink (g_variant_new_string (procfs_name.info.path)));
  }

  g_array_append_val (op->result, info);

beach:
  if (fd != -1)
    close (fd);

  g_free (as_path);
}

void
yszint_system_kill (guint pid)
{
  kill (pid, SIGKILL);
}

gchar *
yszint_temporary_directory_get_system_tmp (void)
{
  return g_strdup (g_get_tmp_dir ());
}
