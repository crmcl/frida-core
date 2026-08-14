#if defined (_MSC_VER) && defined (HAVE_COMPILER_BACKEND_LINKED)

#include <glib.h>

#ifdef HAVE_ARM64
# define YSZINT_CGO_INIT_FUNC _st0_arm64_windows_lib
#elif GLIB_SIZEOF_VOID_P == 8
# define YSZINT_CGO_INIT_FUNC _st0_amd64_windows_lib
#else
# define YSZINT_CGO_INIT_FUNC st0_386_windows_lib
#endif

extern void YSZINT_CGO_INIT_FUNC ();

void
_yszint_compiler_backend_init_go_runtime (void)
{
  YSZINT_CGO_INIT_FUNC ();
}

#else

void
_yszint_compiler_backend_init_go_runtime (void)
{
}

#endif
