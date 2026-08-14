#ifndef __YSZINT_WINDOWS_ICON_HELPERS_H__
#define __YSZINT_WINDOWS_ICON_HELPERS_H__

#include "yszint-core.h"

#define VC_EXTRALEAN
#include <windows.h>
#undef VC_EXTRALEAN

typedef enum _YszintIconSize YszintIconSize;

enum _YszintIconSize
{
  YSZINT_ICON_SMALL,
  YSZINT_ICON_LARGE
};

GVariant * _yszint_icon_from_process_or_file (DWORD pid, WCHAR * filename, YszintIconSize size);

GVariant * _yszint_icon_from_process (DWORD pid, YszintIconSize size);
GVariant * _yszint_icon_from_file (WCHAR * filename, YszintIconSize size);
GVariant * _yszint_icon_from_resource_url (WCHAR * resource_url, YszintIconSize size);

GVariant * _yszint_icon_from_native_icon_handle (HICON icon, YszintIconSize size);

#endif
