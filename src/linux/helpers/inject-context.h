#ifndef __YSZINT_INJECT_CONTEXT_H__
#define __YSZINT_INJECT_CONTEXT_H__

#ifdef NOLIBC
# ifdef __ANDROID__
typedef long pthread_t;
# else
typedef void * pthread_t;
typedef struct _pthread_attr_t pthread_attr_t;
typedef unsigned int socklen_t;
# endif
struct msghdr;
struct sockaddr;
#else
# include <dlfcn.h>
# include <pthread.h>
# include <stdint.h>
# include <sys/mman.h>
# include <sys/socket.h>
#endif

typedef size_t YszintBootstrapStatus;
typedef struct _YszintBootstrapContext YszintBootstrapContext;
typedef struct _YszintLoaderContext YszintLoaderContext;
typedef struct _YszintLibcApi YszintLibcApi;
typedef uint8_t YszintMessageType;
typedef struct _YszintHelloMessage YszintHelloMessage;
typedef struct _YszintByeMessage YszintByeMessage;
typedef int YszintRtldFlavor;

enum _YszintBootstrapStatus
{
  YSZINT_BOOTSTRAP_ALLOCATION_SUCCESS,
  YSZINT_BOOTSTRAP_ALLOCATION_ERROR,

  YSZINT_BOOTSTRAP_SUCCESS,
  YSZINT_BOOTSTRAP_AUXV_NOT_FOUND,
  YSZINT_BOOTSTRAP_TOO_EARLY,
  YSZINT_BOOTSTRAP_LIBC_LOAD_ERROR,
  YSZINT_BOOTSTRAP_LIBC_UNSUPPORTED,
};

struct _YszintBootstrapContext
{
  void * allocation_base;
  size_t allocation_size;

  size_t page_size;
  const char * fallback_ld;
  const char * fallback_libc;
  YszintRtldFlavor rtld_flavor;
  void * rtld_base;
  void * r_brk;
  int enable_ctrlfds;
  int ctrlfds[2];
  YszintLibcApi * libc;
};

struct _YszintLoaderContext
{
  int ctrlfds[2];
  const char * agent_entrypoint;
  const char * agent_data;
  const char * fallback_address;
  const char * temp_file_path; /* Android 16+: HOST-created temp file path for dlopen */
  YszintLibcApi * libc;

  pthread_t worker;
  void * agent_handle;
  void (* agent_entrypoint_impl) (const char * data, int * unload_policy, void * injector_state);
};

struct _YszintLibcApi
{
  int (* printf) (const char * format, ...);
  int (* sprintf) (char * str, const char * format, ...);

  void * (* mmap) (void * addr, size_t length, int prot, int flags, int fd, off_t offset);
  int (* munmap) (void * addr, size_t length);
  int (* socket) (int domain, int type, int protocol);
  int (* socketpair) (int domain, int type, int protocol, int sv[2]);
  int (* connect) (int sockfd, const struct sockaddr * addr, socklen_t addrlen);
  ssize_t (* recvmsg) (int sockfd, struct msghdr * msg, int flags);
  ssize_t (* send) (int sockfd, const void * buf, size_t len, int flags);
  int (* fcntl) (int fd, int cmd, ...);
  int (* close) (int fd);

  int (* pthread_create) (pthread_t * thread, const pthread_attr_t * attr, void * (* start_routine) (void *), void * arg);
  int (* pthread_detach) (pthread_t thread);

  /* File I/O for Android 16+ temp file workaround */
  int (* open) (const char * pathname, int flags, ...);
  ssize_t (* read) (int fd, void * buf, size_t count);
  ssize_t (* write) (int fd, const void * buf, size_t count);
  int (* unlink) (const char * pathname);
  off_t (* lseek) (int fd, off_t offset, int whence);
  int (* fstat) (int fd, void * statbuf);

  void * (* dlopen) (const char * filename, int flags, const void * caller_addr);
  int dlopen_flags;
  int (* dlclose) (void * handle);
  void * (* dlsym) (void * handle, const char * symbol, const void * caller_addr);
  char * (* dlerror) (void);
};

enum _YszintMessageType
{
  YSZINT_MESSAGE_HELLO,
  YSZINT_MESSAGE_READY,
  YSZINT_MESSAGE_ACK,
  YSZINT_MESSAGE_BYE,
  YSZINT_MESSAGE_ERROR_DLOPEN,
  YSZINT_MESSAGE_ERROR_DLSYM,
};

struct _YszintHelloMessage
{
  pid_t thread_id;
};

struct _YszintByeMessage
{
  int unload_policy;
};

enum _YszintRtldFlavor
{
  YSZINT_RTLD_UNKNOWN,
  YSZINT_RTLD_NONE,
  YSZINT_RTLD_GLIBC,
  YSZINT_RTLD_UCLIBC,
  YSZINT_RTLD_MUSL,
  YSZINT_RTLD_ANDROID,
};

#endif
