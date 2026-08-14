#ifndef __YSZINT_LINUX_BPF_H__
#define __YSZINT_LINUX_BPF_H__

#include <glib.h>

G_BEGIN_DECLS

#define YSZINT_BPF_RINGBUF_HEADER_SIZE 8

typedef guint32 YszintBpfRingbufFlags;

enum _YszintBpfRingbufFlags
{
  YSZINT_BPF_RINGBUF_BUSY    = (1U << 31),
  YSZINT_BPF_RINGBUF_DISCARD = (1U << 30),
};

G_END_DECLS

#endif
