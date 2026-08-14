#ifndef __YSZINT_DARWIN_ICON_HELPERS_H__
#define __YSZINT_DARWIN_ICON_HELPERS_H__

#include "yszint-core.h"

typedef gpointer YszintNativeImage;

GVariant * _yszint_icon_from_file (const gchar * filename, guint target_width, guint target_height);
GVariant * _yszint_icon_from_native_image_scaled_to (YszintNativeImage native_image, guint target_width, guint target_height);

#endif
