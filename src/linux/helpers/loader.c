#include "inject-context.h"
#include "syscall.h"

#include <alloca.h>
#include <elf.h>
#include <fcntl.h>
#include <link.h>
#include <stdbool.h>
#include <stddef.h>
#include <unistd.h>
#include <sys/un.h>

#ifndef SOCK_CLOEXEC
# define SOCK_CLOEXEC 0x80000
#endif

typedef int YszintUnloadPolicy;
typedef struct _YszintLinuxInjectorState YszintLinuxInjectorState;
typedef union _YszintControlMessage YszintControlMessage;

enum _YszintUnloadPolicy
{
  YSZINT_UNLOAD_POLICY_IMMEDIATE,
  YSZINT_UNLOAD_POLICY_RESIDENT,
  YSZINT_UNLOAD_POLICY_DEFERRED,
};

struct _YszintLinuxInjectorState
{
  int yszint_ctrlfd;
  int agent_ctrlfd;
};

union _YszintControlMessage
{
  struct cmsghdr header;
  uint8_t storage[CMSG_SPACE (sizeof (int))];
};

static void * yszint_main (void * user_data);

static int yszint_connect (const char * address, const YszintLibcApi * libc);
static bool yszint_send_hello (int sockfd, pid_t thread_id, const YszintLibcApi * libc);
static bool yszint_send_ready (int sockfd, const YszintLibcApi * libc);
static bool yszint_receive_ack (int sockfd, const YszintLibcApi * libc);
static bool yszint_send_bye (int sockfd, YszintUnloadPolicy unload_policy, const YszintLibcApi * libc);
static bool yszint_send_error (int sockfd, YszintMessageType type, const char * message, const YszintLibcApi * libc);

static bool yszint_receive_chunk (int sockfd, void * buffer, size_t length, const YszintLibcApi * api);
static int yszint_receive_fd (int sockfd, const YszintLibcApi * libc);
static bool yszint_send_chunk (int sockfd, const void * buffer, size_t length, const YszintLibcApi * libc);
static void yszint_enable_close_on_exec (int fd, const YszintLibcApi * libc);

static size_t yszint_strlen (const char * str);

static pid_t yszint_getpid (void);
static pid_t yszint_gettid (void);

__attribute__ ((section (".text.entrypoint")))
__attribute__ ((visibility ("default")))
void
yszint_load (YszintLoaderContext * ctx)
{
  ctx->libc->pthread_create (&ctx->worker, NULL, yszint_main, ctx);
}

static void *
yszint_main (void * user_data)
{
  YszintLoaderContext * ctx = user_data;
  const YszintLibcApi * libc = ctx->libc;
  pid_t thread_id;
  YszintUnloadPolicy unload_policy;
  int ctrlfd_for_peer, ctrlfd, agent_codefd, agent_ctrlfd;
  YszintLinuxInjectorState injector_state;

  thread_id = yszint_gettid ();
  unload_policy = YSZINT_UNLOAD_POLICY_IMMEDIATE;
  ctrlfd = -1;
  agent_codefd = -1;
  agent_ctrlfd = -1;

  ctrlfd_for_peer = ctx->ctrlfds[0];
  if (ctrlfd_for_peer != -1)
    libc->close (ctrlfd_for_peer);

  ctrlfd = ctx->ctrlfds[1];
  if (ctrlfd != -1)
  {
    if (!yszint_send_hello (ctrlfd, thread_id, libc))
    {
      libc->close (ctrlfd);
      ctrlfd = -1;
    }
  }
  if (ctrlfd == -1)
  {
    ctrlfd = yszint_connect (ctx->fallback_address, libc);
    if (ctrlfd == -1)
      goto beach;

    if (!yszint_send_hello (ctrlfd, thread_id, libc))
      goto beach;
  }

  if (ctx->agent_handle == NULL)
  {
    char agent_path_buf[128];
    const char * agent_path;
    const void * pretend_caller_addr = libc->close;
    bool use_temp_file = false;

    agent_codefd = yszint_receive_fd (ctrlfd, libc);
    if (agent_codefd == -1)
      goto beach;

    /*
     * Android 16+ rejects dlopen from /proc/self/fd/ paths, so the HOST has
     * already written the agent to a temp file at ctx->temp_file_path; use that
     * path directly. Fall back to the PID-explicit /proc/<pid>/fd path
     * (upstream 17.12, f51327fa) rather than /proc/self: an attached debugger
     * handling the dynamic linker's library-load event reads the new object
     * from this path, and /proc/self would hit the debugger's own fd table and
     * wedge the thread mid dlopen ().
     */
    if (ctx->temp_file_path != NULL && ctx->temp_file_path[0] != '\0')
    {
      /* Use the temp file path provided by the server */
      int i;
      for (i = 0; ctx->temp_file_path[i] && i < 127; i++)
        agent_path_buf[i] = ctx->temp_file_path[i];
      agent_path_buf[i] = '\0';
      agent_path = agent_path_buf;
      use_temp_file = true;
    }
    else
    {
      /* Fallback: PID-explicit fd path (upstream 17.12 fix), not /proc/self */
      libc->sprintf (agent_path_buf, "/proc/%d/fd/%d", yszint_getpid (), agent_codefd);
      agent_path = agent_path_buf;
    }

    ctx->agent_handle = libc->dlopen (agent_path, libc->dlopen_flags, pretend_caller_addr);

    /* Cleanup temp file after dlopen (library is loaded into memory) */
    if (use_temp_file && libc->unlink != NULL)
      libc->unlink (agent_path);

    if (ctx->agent_handle == NULL)
      goto dlopen_failed;

    if (agent_codefd != -1)
    {
      libc->close (agent_codefd);
      agent_codefd = -1;
    }

    ctx->agent_entrypoint_impl = libc->dlsym (ctx->agent_handle, ctx->agent_entrypoint, pretend_caller_addr);
    if (ctx->agent_entrypoint_impl == NULL)
      goto dlsym_failed;
  }

  agent_ctrlfd = yszint_receive_fd (ctrlfd, libc);
  if (agent_ctrlfd != -1)
    yszint_enable_close_on_exec (agent_ctrlfd, libc);

  if (!yszint_send_ready (ctrlfd, libc))
    goto beach;
  if (!yszint_receive_ack (ctrlfd, libc))
    goto beach;

  injector_state.yszint_ctrlfd = ctrlfd;
  injector_state.agent_ctrlfd = agent_ctrlfd;

  ctx->agent_entrypoint_impl (ctx->agent_data, &unload_policy, &injector_state);

  ctrlfd = injector_state.yszint_ctrlfd;
  agent_ctrlfd = injector_state.agent_ctrlfd;

  goto beach;

dlopen_failed:
  {
    yszint_send_error (ctrlfd,
        YSZINT_MESSAGE_ERROR_DLOPEN,
        (libc->dlerror != NULL) ? libc->dlerror () : "Unable to load library",
        libc);
    goto beach;
  }
dlsym_failed:
  {
    yszint_send_error (ctrlfd,
        YSZINT_MESSAGE_ERROR_DLSYM,
        (libc->dlerror != NULL) ? libc->dlerror () : "Unable to find entrypoint",
        libc);
    goto beach;
  }
beach:
  {
    if (unload_policy == YSZINT_UNLOAD_POLICY_IMMEDIATE && ctx->agent_handle != NULL)
      libc->dlclose (ctx->agent_handle);

    if (unload_policy != YSZINT_UNLOAD_POLICY_DEFERRED)
      libc->pthread_detach (ctx->worker);

    if (agent_ctrlfd != -1)
      libc->close (agent_ctrlfd);

    if (agent_codefd != -1)
      libc->close (agent_codefd);

    if (ctrlfd != -1)
    {
      yszint_send_bye (ctrlfd, unload_policy, libc);
      libc->close (ctrlfd);
    }

    return NULL;
  }
}

/* TODO: Handle EINTR. */

static int
yszint_connect (const char * address, const YszintLibcApi * libc)
{
  bool success = false;
  int sockfd;
  struct sockaddr_un addr;
  size_t len;
  const char * c;
  char ch;

  sockfd = libc->socket (AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (sockfd == -1)
    goto beach;

  addr.sun_family = AF_UNIX;
  addr.sun_path[0] = '\0';
  for (c = address, len = 0; (ch = *c) != '\0'; c++, len++)
    addr.sun_path[1 + len] = ch;

  if (libc->connect (sockfd, (struct sockaddr *) &addr, offsetof (struct sockaddr_un, sun_path) + 1 + len) == -1)
    goto beach;

  success = true;

beach:
  if (!success && sockfd != -1)
  {
    libc->close (sockfd);
    sockfd = -1;
  }

  return sockfd;
}

static bool
yszint_send_hello (int sockfd, pid_t thread_id, const YszintLibcApi * libc)
{
  YszintMessageType type = YSZINT_MESSAGE_HELLO;
  YszintHelloMessage hello = {
    .thread_id = thread_id,
  };

  if (!yszint_send_chunk (sockfd, &type, sizeof (type), libc))
    return false;

  return yszint_send_chunk (sockfd, &hello, sizeof (hello), libc);
}

static bool
yszint_send_ready (int sockfd, const YszintLibcApi * libc)
{
  YszintMessageType type = YSZINT_MESSAGE_READY;

  return yszint_send_chunk (sockfd, &type, sizeof (type), libc);
}

static bool
yszint_receive_ack (int sockfd, const YszintLibcApi * libc)
{
  YszintMessageType type;

  if (!yszint_receive_chunk (sockfd, &type, sizeof (type), libc))
    return false;

  return type == YSZINT_MESSAGE_ACK;
}

static bool
yszint_send_bye (int sockfd, YszintUnloadPolicy unload_policy, const YszintLibcApi * libc)
{
  YszintMessageType type = YSZINT_MESSAGE_BYE;
  YszintByeMessage bye = {
    .unload_policy = unload_policy,
  };

  if (!yszint_send_chunk (sockfd, &type, sizeof (type), libc))
    return false;

  return yszint_send_chunk (sockfd, &bye, sizeof (bye), libc);
}

static bool
yszint_send_error (int sockfd, YszintMessageType type, const char * message, const YszintLibcApi * libc)
{
  uint16_t length;

  length = yszint_strlen (message);

  #define YSZINT_SEND_VALUE(v) \
      if (!yszint_send_chunk (sockfd, &(v), sizeof (v), libc)) \
        return false
  #define YSZINT_SEND_BYTES(data, size) \
      if (!yszint_send_chunk (sockfd, data, size, libc)) \
        return false

  YSZINT_SEND_VALUE (type);
  YSZINT_SEND_VALUE (length);
  YSZINT_SEND_BYTES (message, length);

  return true;
}

static bool
yszint_receive_chunk (int sockfd, void * buffer, size_t length, const YszintLibcApi * libc)
{
  void * cursor = buffer;
  size_t remaining = length;

  while (remaining != 0)
  {
    struct iovec io = {
      .iov_base = cursor,
      .iov_len = remaining
    };
    struct msghdr msg;
    ssize_t n;

    /*
     * Avoid inline initialization to prevent the compiler attempting to insert
     * a call to memset.
     */
    msg.msg_name = NULL,
    msg.msg_namelen = 0,
    msg.msg_iov = &io,
    msg.msg_iovlen = 1,
    msg.msg_control = NULL,
    msg.msg_controllen = 0,

    n = libc->recvmsg (sockfd, &msg, 0);
    if (n <= 0)
      return false;

    cursor += n;
    remaining -= n;
  }

  return true;
}

static int
yszint_receive_fd (int sockfd, const YszintLibcApi * libc)
{
  int res;
  uint8_t dummy;
  struct iovec io = {
    .iov_base = &dummy,
    .iov_len = sizeof (dummy)
  };
  YszintControlMessage control;
  struct msghdr msg;

  /*
   * Avoid inline initialization to prevent the compiler attempting to insert
   * a call to memset.
   */
  msg.msg_name = NULL,
  msg.msg_namelen = 0,
  msg.msg_iov = &io,
  msg.msg_iovlen = 1,
  msg.msg_control = &control,
  msg.msg_controllen = sizeof (control),

  res = libc->recvmsg (sockfd, &msg, 0);
  if (res == -1 || res == 0 || msg.msg_controllen == 0)
    return -1;

  return *((int *) CMSG_DATA (CMSG_FIRSTHDR (&msg)));
}

static bool
yszint_send_chunk (int sockfd, const void * buffer, size_t length, const YszintLibcApi * libc)
{
  const void * cursor = buffer;
  size_t remaining = length;

  while (remaining != 0)
  {
    ssize_t n;

    n = libc->send (sockfd, cursor, remaining, MSG_NOSIGNAL);
    if (n == -1)
      return false;

    cursor += n;
    remaining -= n;
  }

  return true;
}

static void
yszint_enable_close_on_exec (int fd, const YszintLibcApi * libc)
{
  libc->fcntl (fd, F_SETFD, libc->fcntl (fd, F_GETFD) | FD_CLOEXEC);
}

static size_t
yszint_strlen (const char * str)
{
  size_t n = 0;
  const char * cursor;

  for (cursor = str; *cursor != '\0'; cursor++)
  {
    asm ("");
    n++;
  }

  return n;
}

static pid_t
yszint_getpid (void)
{
  return yszint_syscall_0 (SYS_getpid);
}

static pid_t
yszint_gettid (void)
{
  return yszint_syscall_0 (SYS_gettid);
}
