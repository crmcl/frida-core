#include "yszint-helper-backend.h"
#include "helpers/inject-context.h"

G_STATIC_ASSERT (sizeof (YszintHelperBootstrapContext) == sizeof (YszintBootstrapContext));
G_STATIC_ASSERT (sizeof (YszintHelperLoaderContext) == sizeof (YszintLoaderContext));
G_STATIC_ASSERT (sizeof (YszintHelperLibcApi) == sizeof (YszintLibcApi));
G_STATIC_ASSERT (sizeof (YszintHelperByeMessage) == sizeof (YszintByeMessage));
