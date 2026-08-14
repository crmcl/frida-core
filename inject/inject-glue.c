#include "inject-glue.h"

#include "yszint-core.h"
#ifdef HAVE_ANDROID
# include "yszint-selinux.h"
#endif

void
yszint_inject_environment_init (void)
{
  yszint_init_with_runtime (YSZINT_RUNTIME_GLIB);

#ifdef HAVE_ANDROID
  yszint_selinux_patch_policy ();
#endif
}
