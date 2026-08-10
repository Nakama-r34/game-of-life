#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <poll.h>
#include <unistd.h>
#include <time.h>
#include <linux/input-event-codes.h>

/////////////////////////////////////////////////////
/// General Typedefs

#include <stdint.h>
typedef uint64_t u64;
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t  u8;

typedef int64_t  s64;
typedef int32_t  s32;
typedef int16_t  s16;
typedef int8_t   s8;

typedef float    f32;
typedef double   f64;

typedef u8 b8;
typedef u32 b32;

/////////////////////////////////////////////////////
/// General Defines

#define true  1
#define false 0

#define global   static
#define local    static
#define function static

/////////////////////////////////////////////////////
/// Memory Defines

#include <string.h>
#define MemoryCopy(dst, src, size)    memmove((dst), (src), (size))
#define MemorySet(dst, byte, size)    memset((dst), (byte), (size))
#define MemoryCompare(a, b, size)     memcmp((a), (b), (size))
#define MemoryStrlen(ptr)             strlen(ptr)

#define MemoryCopyStruct(d,s)  MemoryCopy((d),(s),sizeof(*(d)))
#define MemoryCopyArray(d,s)   MemoryCopy((d),(s),sizeof(d))
#define MemoryCopyTyped(d,s,c) MemoryCopy((d),(s),sizeof(*(d))*(c))
#define MemoryCopyStr8(dst, s) MemoryCopy(dst, (s).str, (s).size)

#define MemoryZero(s,z)       memset((s),0,(z))
#define MemoryZeroStruct(s)   MemoryZero((s),sizeof(*(s)))
#define MemoryZeroArray(a)    MemoryZero((a),sizeof(a))
#define MemoryZeroTyped(m,c)  MemoryZero((m),sizeof(*(m))*(c))

#define MemoryMatch(a,b,z)     (MemoryCompare((a),(b),(z)) == 0)
#define MemoryMatchStruct(a,b)  MemoryMatch((a),(b),sizeof(*(a)))
#define MemoryMatchArray(a,b)   MemoryMatch((a),(b),sizeof(a))

/////////////////////////////////////////////////////
/// Macro Magic


#define ArrayCount(a) (sizeof(a) / sizeof(*(a)))

#define IntFromPtr(p) (u64)((u8*)p - (u8*)0)
#define PtrFromInt(n) (void*)((u8*)0 + (n))

#define Member(T, m) (((T*)0)->m)
#define OffsetOfMember(T, m) IntFromPtr(&Member(T, m))

#define Abs(x) abs((x));
#define Min(a, b) (((a) < (b))?(a):(b))
#define Max(a, b) (((a) > (b))?(a):(b))
#define Clamp(a, n, b) (Max(Min((b), (n)), (a)))

#define ClampTop(a, b) Min(a, b)
#define ClampBot(a, b) Max(a, b)

#define Compose64Bit(a,b)  ((((u64)a) << 32) | ((u64)b))
#define Compose32Bit(a,b)  ((((u32)a) << 16) | ((u32)b))
#define AlignPow2(x,b)     (((x) + (b) - 1)&(~((b) - 1)))
#define AlignDownPow2(x,b) ((x)&(~((b) - 1)))
#define AlignPadPow2(x,b)  ((0-(x)) & ((b) - 1))
#define IsPow2(x)          ((x)!=0 && ((x)&((x)-1))==0)
#define IsPow2OrZero(x)    ((((x) - 1)&(x)) == 0)


/////////////////////////////////////////////////////
/// Wayland Structures

#define WAYLAND_STR_MAX_SIZE 64
typedef struct wayland_str_t wayland_str_t;
struct wayland_str_t {
  u32 size;
  u8  str[WAYLAND_STR_MAX_SIZE];
};

#define WAYLAND_MAX_MSG_SIZE 128
typedef struct wayland_message_t wayland_message_t; 
struct wayland_message_t {
  u32 object;
  u16 opcode;
  u16 size;
  u8  data[WAYLAND_MAX_MSG_SIZE];
};

typedef enum wayland_event_t wayland_event_t;
enum wayland_event_t {
  EVENT_NONE,
  EVENT_WL_REGISTRY_GLOBAL,
  EVENT_WL_DISPLAY_ERROR,
  EVENT_WL_DISPLAY_DELETE_ID,
  EVENT_WL_SHM_FORMAT,
  EVENT_WL_BUFFER_RELEASE,
  EVENT_WL_CALLBACK_FRAME_DONE,
  EVENT_WL_CALLBACK_SYNC_DONE,
  EVENT_XDG_WM_BASE_PING,
  EVENT_XDG_TOPLEVEL_CONFIGURE,
  EVENT_XDG_SURFACE_CONFIGURE,
  EVENT_XDG_TOPLEVEL_CLOSE,
  EVENT_XDG_TOPLEVEL_WM_CAPABILITIES,
  EVENT_WL_SURFACE_PREFFERED_BUFFER_SCALE,
  EVENT_WL_SURFACE_PREFFERED_BUFFER_TRANSFORM,
  EVENT_WL_SEAT_NAME,
  EVENT_WL_SEAT_CAPABILITIES,
  EVENT_WL_KEYBOARD_KEYMAP,
  EVENT_WL_KEYBOARD_ENTER,
  EVENT_WL_KEYBOARD_LEAVE,
  EVENT_WL_KEYBOARD_KEY,
  EVENT_WL_KEYBOARD_MODIFIERS,
  EVENT_WL_KEYBOARD_REPEAT_INFO,
  EVENT_WL_POINTER_ENTER,
  EVENT_WL_POINTER_LEAVE,
  EVENT_WL_POINTER_MOTION,
  EVENT_WL_POINTER_BUTTON,
  EVENT_WL_POINTER_AXIS,
  EVENT_WL_POINTER_FRAME,
  EVENT_UNKNOWN,
};

/////////////////////////////////////////////////////
/// Internal Helper Structs

#define WAYLAND_ID_FREE_LIST_LEN 64
typedef struct wayland__id_t wayland__id_t;
struct wayland__id_t {
  u32 current_id;
  u32 free_list[WAYLAND_ID_FREE_LIST_LEN];
  u32 free_list_count;
};

typedef enum wayland__state_state_t wayland__state_state_t;
enum wayland__state_state_t {
  STATE_NONE,
  STATE_SURFACE_ACKED_CONFIGURE,
  STATE_DONE,
  STATE_BUFFER_RELEASED,
  STATE_DRAW_FRAME,
};

typedef struct wayland__state_t wayland__state_t;
struct wayland__state_t {
  struct {
    u32 frame;
    u32 sync;
  } wl_callback;
  u32 wl_registry;
  u32 wl_shm;
  u32 wl_shm_pool;
  u32 wl_buffer;
  b8 buffer_release;
  u32 xdg_wm_base;
  u32 xdg_surface;
  u32 wl_compositor;
  u32 wl_seat;
  u32 wl_keyboard;
  u32 current_key;
  u32 wl_pointer;
  u32 wl_surface;
  u32 xdg_toplevel;
  u32 zxdg_toplevel_decoration;
  u32 zxdg_decoration_manager;
  u32 stride;
  struct {
    b8 init;
    b8 pending;
    u32 w;
    u32 h;
  } resize_request;
  u32 w;
  u32 h;
  struct {
    f64 x;
    f64 y;
    u16 button;
  } mouse;
  u32 shm_pool_size;
  u8 *shm_pool_data;
  int shm_fd;
  void *new_buffer;

  wayland__state_state_t state;
};

typedef struct wayland__read_buf_t wayland__read_buf_t;
struct wayland__read_buf_t {
  struct pollfd fds[1];
  char data[16384];
  s64 size;
  u64 used;
};


/////////////////////////////////////////////////////
/// Globals and opcodes

global const u32 wayland_display_object_id = 1;
global const u16 wayland_wl_display_get_registry_opcode = 1;
global const u16 wayland_wl_display_sync_opcode = 0;
global const u16 wayland_wl_display_error_event = 0;
global const u16 wayland_wl_display_delete_id_event = 1;

global const u16 wayland_wl_registry_event_global = 0;
global const u16 wayland_wl_registry_bind_opcode = 0;

global const u16 wayland_wl_shm_create_pool_opcode = 0;
global const u16 wayland_wl_shm_pool_create_buffer_opcode = 0;
global const u16 wayland_wl_buffer_event_release = 0;
global const u16 wayland_wl_shm_pool_event_format = 0;

global const u16 wayland_wl_surface_commit_opcode = 6;
global const u16 wayland_wl_surface_attach_opcode = 1;
global const u16 wayland_wl_surface_event_preffered_buffer_scale = 2;
global const u16 wayland_wl_surface_event_preffered_buffer_transform = 3;

global const u16 wayland_wl_compositor_create_surface_opcode = 0;

global const u16 wayland_xdg_wm_base_pong_opcode = 3;
global const u16 wayland_xdg_wm_base_get_xdg_surface_opcode = 2;
global const u16 wayland_xdg_wm_base_event_ping = 0;

global const u16 wayland_xdg_toplevel_event_configure = 0;
global const u16 wayland_xdg_toplevel_event_close = 1;
global const u16 wayland_xdg_toplevel_event_wm_capabilities = 3;

global const u16 wayland_xdg_surface_ack_configure_opcode = 4;
global const u16 wayland_xdg_surface_get_toplevel_opcode = 1;
global const u16 wayland_xdg_surface_event_configure = 0;

global const u32 wayland_format_xrgb8888 = 1;
global const u32 wayland_header_size = 8;
global const u32 wayland_color_channels = 4;

global wayland__id_t wayland__id = { .current_id = 1 };
global wayland__read_buf_t wayland__read_buf = {0};
global wayland__state_t wayland__state = { .resize_request.init = true };

/////////////////////////////////////////////////////
/// Wayland helper functions

#define wayland__log_info(...) fprintf(stderr, __VA_ARGS__)

#if defined(WAYLAND_DEBUG)
  #define wayland__log_debug(...) \
    fprintf(stderr, __VA_ARGS__)
    // fprintf(stderr, "%s:%d %s\t", __FILE__, __LINE__, __func__); \

  #define wayland__assert(exp)    assert(exp);
#else
  #define wayland__log_debug(...) (void)"Not in debug mode";
  #define wayland__assert(exp)    (void)(exp);
#endif

function void wayland__free_id(u32 free_id) {
  wayland__id.free_list[wayland__id.free_list_count++] = free_id;
}

function u32 wayland__new_id() {
  if (wayland__id.free_list_count < 1) {
    return wayland__id.current_id++;
  }
  else {
    return wayland__id.free_list[--wayland__id.free_list_count];
  }
}

function void wayland__write_u32(u8 *buf, u16 *size, u32 data) {
  MemoryCopy(buf + *size, &data, 4);
  *size += 4;
  return;
}

function void wayland__write_str(u8 *buf, u16 *size, wayland_str_t *data) {
  u32 padded_size = AlignPow2(data->size, 4);
  wayland__write_u32(buf, size, data->size);
  MemoryCopy(buf + *size, data->str, padded_size);
  *size += padded_size;
  return;
}

function wayland_message_t wayland__message_from_data(char* data, u64* size) {
  wayland_message_t msg;
  MemoryCopy(&msg, data, wayland_header_size);
  MemoryCopy(msg.data, data + wayland_header_size, msg.size);
  *size -= msg.size;
  return msg;
}

function u32 wayland__u32_from_msg(wayland_message_t msg, u16* size) {
  u32 val = *(u32 *)(msg.data + msg.size - *size);
  *size -= 4;
  return val;
}

function wayland_str_t* wayland__str_from_msg(wayland_message_t msg, wayland_str_t *str, u16* size) {
  u32 str_size = wayland__u32_from_msg(msg, size);
  u32 padded_str_size = AlignPow2(str_size, 4);
  str->size = str_size;
  MemoryCopy(str->str, msg.data + msg.size - *size, str_size);
  *size -= padded_str_size;
  return str;
}

function b8 wayland__str_match(wayland_str_t a, wayland_str_t b) {
  if(a.size == b.size) {
    return MemoryMatch(a.str, b.str, a.size);
  }
  return false;
}

function int wayland__create_shm_fd(u64 size) {
  char name[255] = "/";
  for (u64 i = 1; i < ArrayCount(name) - 1; i++) {
    name[i] = ((double)rand()) / (double)RAND_MAX * 26 + 'a';
  }

  int fd = shm_open(name, O_RDWR | O_EXCL | O_CREAT, 0600);
  if (fd == -1) return -1;

  wayland__assert(shm_unlink(name) != -1);

  if (ftruncate(fd, size) == -1) return -1;

  wayland__state.shm_fd = fd;

  return fd;
}

function void* wayland__create_shm_data(int fd, u64 size) {
  void* data = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  wayland__assert((void*)-1 != data);
  wayland__assert(data != NULL);

  wayland__state.shm_pool_size = size;
  wayland__state.shm_pool_data = data;

  return data;
}

#define wayland__str_lit(s) (wayland_str_t){ .size = sizeof(s), .str = s }


/////////////////////////////////////////////////////
/// Wayland functions

/*
 Type explainations: https://python-wayland.org/wireformat/ 
 int =  s32
 uint = u32
 fixed = weird
 string = u32 size_with_null + u8 *str + padding to next u32
 object = u32
 new_id = u32
 array = same as string
*/


/////////////////////////////////////////////////////
/// Wayland Display

function int wayland_wl_display_connect() {
  char *xdg_runtime_dir = getenv("XDG_RUNTIME_DIR");
  if (xdg_runtime_dir == NULL) return 0;

  struct sockaddr_un addr = { .sun_family = AF_UNIX };

  char *wayland_display = getenv("WAYLAND_DISPLAY");
  if (wayland_display == NULL) {
    // TODO: Dirty fix, must be wayland-0
    MemoryCopy(wayland_display, "wayland-1", 10);
  }

  MemoryCopy(addr.sun_path, xdg_runtime_dir, strlen(xdg_runtime_dir));
  MemoryCopy(addr.sun_path + strlen(xdg_runtime_dir), "/", 1);
  MemoryCopy(addr.sun_path + strlen(xdg_runtime_dir) + 1, wayland_display, strlen(wayland_display));

  int fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd == -1) return 0;

  if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) return 0;

  // int flags = fcntl(fd, F_GETFL, 0);
  // fcntl(fd, F_SETFL, flags | O_NONBLOCK);

  struct timeval tv = {0};
  wayland__assert(gettimeofday(&tv, NULL) != -1);
  srand(tv.tv_sec * 1000 * 1000 + tv.tv_usec);

  wayland__new_id(); 
  return fd;
}

function u32 wayland_wl_display_get_registry(int fd) {
  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = wayland_display_object_id,
    .opcode = wayland_wl_display_get_registry_opcode,
  };

  wayland__write_u32(msg.data, &msg.size, id);

  msg.size += wayland_header_size;
  if (send(fd, (void *)&msg, msg.size, 0) != msg.size) {
    exit(errno);
  }

  wayland__log_debug("-> wl_display@%u.get_registry: wl_registry=%d\n", wayland_display_object_id, id);
  wayland__state.wl_registry = id;
  return id;
}

function u32 wayland_wl_display_sync(int fd) {
  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = wayland_display_object_id,
    .opcode = 0,
  };

  wayland__write_u32(msg.data, &msg.size, id);

  msg.size += wayland_header_size;
  if (send(fd, (void *)&msg, msg.size, 0) != msg.size) {
    exit(errno);
  }

  wayland__log_debug("-> wl_display@%u.sync: wl_callback=%d\n", wayland_display_object_id, id);
  wayland__state.wl_callback.sync = id;
  return id;
}

/////////////////////////////////////////////////////
/// Wayland Registry

function u32 wayland_wl_registry_bind(int fd, u32 wl_registry, u32 name, wayland_str_t* interface, u32 version) {
  wayland__assert(wl_registry > 0);

  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = wl_registry,
    .opcode = wayland_wl_registry_bind_opcode,
  };

  wayland__write_u32(msg.data, &msg.size, name);
  wayland__write_str(msg.data, &msg.size, interface);
  wayland__write_u32(msg.data, &msg.size, version);
  wayland__write_u32(msg.data, &msg.size, id);

  msg.size += wayland_header_size;

  if (send(fd, (void *)&msg, msg.size, 0) != msg.size) {
    exit(errno);
  };

  wayland__log_debug("-> wl_registry@%u.bind: name=%u interface=%.*s@%u version=%d\n", wl_registry, name, interface->size, interface->str, id, version);
  return id;
}

/////////////////////////////////////////////////////
/// Wayland Compositor

function u32 wayland_wl_compositor_create_surface(int fd, u32 wl_compositor) {
  wayland__assert(wl_compositor > 0);

  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = wl_compositor,
    .opcode = wayland_wl_compositor_create_surface_opcode,
  };

  wayland__write_u32(msg.data, &msg.size, id);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0)) {
    exit(errno);
  }

  wayland__log_debug("-> wl_compositor@%u.create_surface: wl_surface=%u\n", wl_compositor, id);
  wayland__state.wl_surface = id;
  return id;
}

/////////////////////////////////////////////////////
/// Wayland Shared Memory

function u32 wayland_wl_shm_create_pool(int fd, u32 wl_shm, int shm_fd, u32 shm_pool_size) {
  wayland__assert(wl_shm > 0);
  wayland__assert(shm_pool_size > 0);

  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = wl_shm,
    .opcode = wayland_wl_shm_create_pool_opcode,
  };

  wayland__write_u32(msg.data, &msg.size, id);
  wayland__write_u32(msg.data, &msg.size, shm_pool_size);
  msg.size += wayland_header_size;

  // Send the file descriptor as ancillary data.
  // UNIX/Macros monstrosities ahead.
  // Just the way you have to send fd's in linux
  u8 buf[CMSG_SPACE(sizeof(shm_fd))] = {0};

  struct iovec io = {.iov_base = (void *)&msg, .iov_len = msg.size};
  struct msghdr socket_msg = {
      .msg_iov = &io,
      .msg_iovlen = 1,
      .msg_control = buf,
      .msg_controllen = sizeof(buf),
  };

  struct cmsghdr *cmsg = CMSG_FIRSTHDR(&socket_msg);
  cmsg->cmsg_level = SOL_SOCKET;
  cmsg->cmsg_type = SCM_RIGHTS;
  cmsg->cmsg_len = CMSG_LEN(sizeof(shm_fd));

  *((int *)CMSG_DATA(cmsg)) = shm_fd;
  socket_msg.msg_controllen = CMSG_SPACE(sizeof(shm_fd));

  if (sendmsg(fd, &socket_msg, 0) == -1)
    exit(errno);

  wayland__log_debug("-> wl_shm@%u.create_pool: wl_shm_pool=%u\n", wl_shm, id);
  wayland__state.wl_shm_pool = id;
  return id;
}

/////////////////////////////////////////////////////
/// Wayland Shared Memory Pool

function u32 wayland_wl_shm_pool_create_buffer(int fd, u32 wl_shm_pool, u32 offset, u32 width, u32 height, u32 stride, u32 format) {
  wayland__assert(wl_shm_pool > 0);

  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = wl_shm_pool,
    .opcode = wayland_wl_shm_pool_create_buffer_opcode,
  };

  wayland__write_u32(msg.data, &msg.size, id);
  wayland__write_u32(msg.data, &msg.size, offset);
  wayland__write_u32(msg.data, &msg.size, width);
  wayland__write_u32(msg.data, &msg.size, height);
  wayland__write_u32(msg.data, &msg.size, stride);
  wayland__write_u32(msg.data, &msg.size, format);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> wl_shm_pool@%u.create_buffer: wl_buffer=%u width=%u height=%u\n", wl_shm_pool, id, width, height);
  wayland__state.wl_buffer = id;
  return id;
}

function void wayland_wl_shm_pool_destroy(int fd, u32 wl_shm_pool) {
  wayland__assert(wl_shm_pool > 0);
  wayland_message_t msg = {
    .object = wl_shm_pool,
    .opcode = 1,
  };

  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> wl_shm_pool@%u.destroy: \n", wl_shm_pool);
  wayland__state.wl_shm_pool = 0;
  return;
}

/////////////////////////////////////////////////////
/// Wayland Surface

function void wayland_wl_surface_attach(int fd, u32 wl_surface, u32 wl_buffer, u32 x, u32 y) {
  wayland__assert(wl_surface > 0);
  wayland__assert(wl_buffer > 0);

  wayland_message_t msg = {
    .object = wl_surface,
    .opcode = wayland_wl_surface_attach_opcode,
  };

  wayland__write_u32(msg.data, &msg.size, wl_buffer);
  wayland__write_u32(msg.data, &msg.size, x);
  wayland__write_u32(msg.data, &msg.size, y);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> wl_surface@%u.attach: wl_buffer=%u\n", wl_surface, wl_buffer);
  return;
}

function void wayland_wl_surface_damage(int fd, u32 wl_surface, s32 x, s32 y, u32 width, u32 height) {
  wayland__assert(wl_surface > 0);

  wayland_message_t msg = {
    .object = wl_surface,
    .opcode = 2,
  };

  wayland__write_u32(msg.data, &msg.size, x);
  wayland__write_u32(msg.data, &msg.size, y);
  wayland__write_u32(msg.data, &msg.size, width);
  wayland__write_u32(msg.data, &msg.size, height);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> wl_surface@%u.damage: x=%d y=%d width=%u height=%u\n", wl_surface, x, y, width, height);
  return;
}

function u32 wayland_wl_surface_frame(int fd, u32 wl_surface) {
  wayland__assert(wl_surface > 0);

  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = wl_surface,
    .opcode = 3,
  };

  wayland__write_u32(msg.data, &msg.size, id);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> wl_surface@%u.frame: callback=%u\n", wl_surface, id);
  wayland__state.wl_callback.frame = id;
  return id;
}

function void wayland_wl_surface_commit(int fd, u32 wl_surface) {
  wayland__assert(wl_surface > 0);

  wayland_message_t msg= {
    .object = wl_surface,
    .opcode = wayland_wl_surface_commit_opcode,
  };

  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> wl_surface@%u.commit: \n", wl_surface);
  return;
}

/////////////////////////////////////////////////////
/// Wayland Seat

function u32 wayland_wl_seat_get_pointer(int fd, u32 wl_seat) {
  wayland__assert(wl_seat > 0);

  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = wl_seat,
    .opcode = 0,
  };

  wayland__write_u32(msg.data, &msg.size, id);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> wl_seat@%u.get_pointer: wl_pointer=%u\n", wl_seat, id);
  wayland__state.wl_pointer = id;
  return id;
}

function u32 wayland_wl_seat_get_keyboard(int fd, u32 wl_seat) {
  wayland__assert(wl_seat > 0);

  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = wl_seat,
    .opcode = 1,
  };

  wayland__write_u32(msg.data, &msg.size, id);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> wl_seat@%u.get_keyboard: wl_keayboard=%u\n", wl_seat, id);
  wayland__state.wl_keyboard = id;
  return id;
}

/////////////////////////////////////////////////////
/// XDG Window Manager Base 

function void wayland_xdg_wm_base_pong(int fd, u32 xdg_wm_base, u32 ping) {
  wayland__assert(xdg_wm_base > 0);

  // xdg_wm_base::pong(uint serial);
  wayland_message_t msg = {
    .object = xdg_wm_base,
    .opcode = wayland_xdg_wm_base_pong_opcode,
  };

  wayland__write_u32(msg.data, &msg.size, ping);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0)) {
    exit(errno);
  }

  wayland__log_debug("-> xdg_wm_base@%u.pong: ping=%u\n", xdg_wm_base, ping);
  return;
}

function u32 wayland_xdg_wm_base_get_xdg_surface(int fd, u32 xdg_wm_base, u32 wl_surface) {
  wayland__assert(xdg_wm_base > 0);
  wayland__assert(wl_surface > 0);

  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = xdg_wm_base,
    .opcode = wayland_xdg_wm_base_get_xdg_surface_opcode,
  };

  wayland__write_u32(msg.data, &msg.size, id);
  wayland__write_u32(msg.data, &msg.size, wl_surface);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> xdg_wm_base@%u.get_xdg_surface: xdg_surface=%u wl_surface=%u\n", xdg_wm_base, id, wl_surface);
  wayland__state.xdg_surface = id;
  return id;
}

/////////////////////////////////////////////////////
/// XDG Surface

function void wayland_xdg_surface_ack_configure(int fd, u32 xdg_surface, u32 configure) {
  wayland__assert(xdg_surface > 0);

  wayland_message_t msg = {
    .object = xdg_surface,
    .opcode = wayland_xdg_surface_ack_configure_opcode,
  };

  wayland__write_u32(msg.data, &msg.size, configure);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> xdg_surface@%u.ack_configure: configure=%u\n", xdg_surface, configure);
  return;
}

function u32 wayland_xdg_surface_get_toplevel(int fd, u32 xdg_surface) {
  wayland__assert(xdg_surface > 0);

  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = xdg_surface,
    .opcode = wayland_xdg_surface_get_toplevel_opcode,
  };

  wayland__write_u32(msg.data, &msg.size, id);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> xdg_surface@%u.get_toplevel: xdg_toplevel=%u\n", xdg_surface, id);
  wayland__state.xdg_toplevel = id;
  return id;
}

function void wayland_xdg_surface_set_window_geometry(int fd, u32 xdg_surface, u32 x, u32 y, u32 width, u32 height) {
  wayland__assert(xdg_surface > 0);

  wayland_message_t msg= {
    .object = xdg_surface,
    .opcode = 3,
  };

  wayland__write_u32(msg.data, &msg.size, x);
  wayland__write_u32(msg.data, &msg.size, y);
  wayland__write_u32(msg.data, &msg.size, width);
  wayland__write_u32(msg.data, &msg.size, height);

  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> xdg_surface@%u.set_window_geometry: x=%u y=%u width=%u height=%u\n", xdg_surface, x, y, width, height);
}

/////////////////////////////////////////////////////
/// Wayland Buffer

function void wayland_wl_buffer_destroy(int fd, u32 wl_buffer) {
  wayland__assert(wl_buffer > 0);

  wayland_message_t msg= {
    .object = wl_buffer,
    .opcode = 0,
  };

  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> wl_buffer@%u.destroy: \n", wl_buffer);
  wayland__state.wl_buffer = 0;
  return;
}

/////////////////////////////////////////////////////
/// Wayland Serverside Decorations (unstable)

function void wayland_zxdg_decoration_manager_destroy(int fd, u32 zxdg_decoration_manager) {
  wayland__assert(zxdg_decoration_manager > 0);

  wayland_message_t msg = {
    .object = zxdg_decoration_manager,
    .opcode = 0,
  };

  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> zxdg_decoration_manager@%u.destroy: \n", zxdg_decoration_manager);
  return;
}

function u32 wayland_zxdg_decoration_manager_get_toplevel_decoration(int fd, u32 zxdg_decoration_manager) {
  wayland__assert(zxdg_decoration_manager > 0);

  u32 id = wayland__new_id();
  wayland_message_t msg = {
    .object = zxdg_decoration_manager,
    .opcode = 1,
  };

  wayland__write_u32(msg.data, &msg.size, id);
  wayland__write_u32(msg.data, &msg.size, wayland__state.xdg_toplevel);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> zxdg_decoration_manager@%u.get_toplevel_decoration: zxdg_toplevel_decoration=%u\n", zxdg_decoration_manager, id);
  return id;
}

function void wayland_zxdg_toplevel_decoration_set_mode(int fd, u32 zxdg_toplevel_decoration, u32 mode) {
  wayland__assert(zxdg_toplevel_decoration > 0);

  wayland_message_t msg = {
    .object = zxdg_toplevel_decoration,
    .opcode = 1,
  };

  wayland__write_u32(msg.data, &msg.size, mode);
  msg.size += wayland_header_size;

  if ((s64)msg.size != send(fd, (void *)&msg, msg.size, 0))
    exit(errno);

  wayland__log_debug("-> zxdg_toplevel_decoration@%u.set_mode: mode=%u\n", zxdg_toplevel_decoration, mode);
  return;
}

/////////////////////////////////////////////////////
/// Wayland Events

/////////////////////////////////////////////////////
/// 

function void wayland_poll(int fd) {
  if (wayland__read_buf.fds[0].fd == 0) {
    wayland__read_buf.fds[0].fd = fd;
    wayland__read_buf.fds[0].events = POLLIN;
  }

  poll(wayland__read_buf.fds, 1, -1);
}

function b8 wayland_get_message(int fd, wayland_message_t *msg) {

  if((wayland__read_buf.fds[0].revents & POLLIN) && 
     (wayland__read_buf.size == 0)) {
    MemoryZero(wayland__read_buf.data, sizeof(wayland__read_buf.data));
    s64 size = recv(fd, wayland__read_buf.data, sizeof(wayland__read_buf.data), 0);
    if (size == -1) {
      wayland__log_debug("Error reading from fd\n");
      exit(errno);
    }

    wayland__read_buf.fds[0].revents = 0;
    wayland__read_buf.size = size;
    wayland__read_buf.used = 0;
  }

  if(wayland__read_buf.size > 0) {
    wayland_message_t *temp = (wayland_message_t *)(wayland__read_buf.data + wayland__read_buf.used);
    u32 msg_size = temp->size;
    MemoryCopy(msg, wayland__read_buf.data + wayland__read_buf.used, msg_size);
    wayland__read_buf.used += msg_size;
    wayland__read_buf.size -= msg_size;
    return true;
  }

  return false;
}

function wayland_event_t wayland_get_event(wayland_message_t msg) {

  u32 object = msg.object;
  u32 opcode = msg.opcode;

  if(object == wayland_display_object_id) {
    if(opcode == wayland_wl_display_error_event) return EVENT_WL_DISPLAY_ERROR;
    else if(opcode == wayland_wl_display_delete_id_event) return EVENT_WL_DISPLAY_DELETE_ID;
  }
  else if(object == wayland__state.wl_registry) {
    if(opcode == wayland_wl_registry_event_global) return EVENT_WL_REGISTRY_GLOBAL;
  }
  else if(object == wayland__state.wl_shm) {
    if(opcode == wayland_wl_shm_pool_event_format) return EVENT_WL_SHM_FORMAT;
  }
  else if(object == wayland__state.wl_buffer) {
    if(opcode == wayland_wl_buffer_event_release) return EVENT_WL_BUFFER_RELEASE;
  }
  else if(object == wayland__state.xdg_wm_base) {
    if(opcode == wayland_xdg_wm_base_event_ping) return EVENT_XDG_WM_BASE_PING;
  }
  else if(object == wayland__state.xdg_toplevel) {
    if(opcode == wayland_xdg_toplevel_event_configure) return EVENT_XDG_TOPLEVEL_CONFIGURE;
    else if(opcode == wayland_xdg_toplevel_event_close) return EVENT_XDG_TOPLEVEL_CLOSE;
    else if(opcode == wayland_xdg_toplevel_event_wm_capabilities) return EVENT_XDG_TOPLEVEL_WM_CAPABILITIES;
  }
  else if(object == wayland__state.wl_surface) {
    if(opcode == wayland_wl_surface_event_preffered_buffer_scale) return EVENT_WL_SURFACE_PREFFERED_BUFFER_SCALE;
    else if(opcode == wayland_wl_surface_event_preffered_buffer_transform) return EVENT_WL_SURFACE_PREFFERED_BUFFER_TRANSFORM;
  }
  else if(object == wayland__state.xdg_surface) {
    if(opcode == wayland_xdg_surface_event_configure) return EVENT_XDG_SURFACE_CONFIGURE;
  }
  else if(object == wayland__state.wl_callback.frame) {
    if(opcode == 0) return EVENT_WL_CALLBACK_FRAME_DONE;
  }
  else if(object == wayland__state.wl_callback.sync) {
    if(opcode == 0) return EVENT_WL_CALLBACK_SYNC_DONE;
  }
  else if(object == wayland__state.wl_seat) {
    if(opcode == 0) return EVENT_WL_SEAT_CAPABILITIES;
    if(opcode == 1) return EVENT_WL_SEAT_NAME;
  }
  else if(object == wayland__state.wl_keyboard) {
    if(opcode == 0) return EVENT_WL_KEYBOARD_KEYMAP;
    if(opcode == 1) return EVENT_WL_KEYBOARD_ENTER;
    if(opcode == 2) return EVENT_WL_KEYBOARD_LEAVE;
    if(opcode == 3) return EVENT_WL_KEYBOARD_KEY;
    if(opcode == 4) return EVENT_WL_KEYBOARD_MODIFIERS;
    if(opcode == 5) return EVENT_WL_KEYBOARD_REPEAT_INFO;
  }
  else if(object == wayland__state.wl_pointer) {
    if(opcode == 0) return EVENT_WL_POINTER_ENTER;
    if(opcode == 1) return EVENT_WL_POINTER_LEAVE;
    if(opcode == 2) return EVENT_WL_POINTER_MOTION;
    if(opcode == 3) return EVENT_WL_POINTER_BUTTON;
    if(opcode == 4) return EVENT_WL_POINTER_AXIS;
    if(opcode == 5) return EVENT_WL_POINTER_FRAME;
  }

  return EVENT_UNKNOWN;
}

function u32 wayland_new_buffer(int fd, wayland__state_t *state) {
  if(state->wl_buffer) {
    wayland_wl_buffer_destroy(fd, state->wl_buffer);
    munmap(state->shm_pool_data, state->shm_pool_size);
    close(state->shm_fd);
  }

  state->stride = state->w * wayland_color_channels;
  state->shm_pool_size = state->h * state->stride;

  state->shm_fd = wayland__create_shm_fd(state->shm_pool_size);
  state->shm_pool_data = wayland__create_shm_data(state->shm_fd, state->shm_pool_size);
  state->wl_shm_pool = wayland_wl_shm_create_pool(fd, state->wl_shm, state->shm_fd, state->shm_pool_size);
  state->wl_buffer = wayland_wl_shm_pool_create_buffer(
      fd, state->wl_shm_pool, 0, 
      state->w, state->h,
      state->stride, wayland_format_xrgb8888
  );
  wayland_wl_shm_pool_destroy(fd, state->wl_shm_pool);
  state->wl_shm_pool = 0;
  return state->wl_buffer;
}

typedef struct color_t color_t;
struct color_t {
  u8 b;
  u8 g;
  u8 r;
  u8 x;
};

function void wayland_handle_event(int fd, wayland_event_t event, wayland_message_t msg) {
  u32 object = msg.object;
  u16 opcode = msg.opcode;
  u16 msg_size = msg.size;

  switch(event) {
    case(EVENT_WL_REGISTRY_GLOBAL): {
      u32 name = wayland__u32_from_msg(msg, &msg_size);
      wayland_str_t interface = {0};
      wayland__str_from_msg(msg, &interface, &msg_size);
      u32 version = wayland__u32_from_msg(msg, &msg_size);

      wayland__log_debug("<- wl_registry@%u.global: name=%u interface=%.*s version=%u\n",
             wayland__state.wl_registry, name, (int)interface.size, interface.str, version);

      wayland_str_t wl_shm_interface = wayland__str_lit("wl_shm");
      if (wayland__str_match(wl_shm_interface, interface)) {
        wayland__state.wl_shm = wayland_wl_registry_bind(fd, wayland__state.wl_registry, name, &interface, version);
      }

      wayland_str_t xdg_wm_base_interface = wayland__str_lit("xdg_wm_base");
      if (wayland__str_match(xdg_wm_base_interface, interface)) {
        wayland__state.xdg_wm_base = wayland_wl_registry_bind(fd, wayland__state.wl_registry, name, &interface, version);
      }

      wayland_str_t wl_compositor_interface = wayland__str_lit("wl_compositor");
      if (wayland__str_match(wl_compositor_interface, interface)) {
        wayland__state.wl_compositor = wayland_wl_registry_bind(fd, wayland__state.wl_registry, name, &interface, version);
      }

      wayland_str_t wl_seat_interface = wayland__str_lit("wl_seat");
      if (wayland__str_match(wl_seat_interface, interface)) {
        wayland__state.wl_seat = wayland_wl_registry_bind(fd, wayland__state.wl_registry, name, &interface, version);
      }

      wayland_str_t zxdg_decoration_manager_interface = wayland__str_lit("zxdg_decoration_manager_v1");
      if (wayland__str_match(zxdg_decoration_manager_interface, interface)) {
        wayland__state.zxdg_decoration_manager = wayland_wl_registry_bind(fd, wayland__state.wl_registry, name, &interface, version);
      }

      if (wayland__state.zxdg_decoration_manager != 0 && wayland__state.zxdg_toplevel_decoration == 0) {
        wayland__state.zxdg_toplevel_decoration = wayland_zxdg_decoration_manager_get_toplevel_decoration(fd, wayland__state.zxdg_decoration_manager);
        wayland_zxdg_decoration_manager_destroy(fd, wayland__state.zxdg_decoration_manager);
      }

      if (wayland__state.wl_compositor != 0 && wayland__state.wl_shm != 0 &&
          wayland__state.xdg_wm_base != 0 &&
          wayland__state.wl_surface == 0) { // Bind phase complete, need to create surface.

        wayland__state.wl_surface = wayland_wl_compositor_create_surface(fd, wayland__state.wl_compositor);
        wayland__state.xdg_surface = wayland_xdg_wm_base_get_xdg_surface(fd, wayland__state.xdg_wm_base, wayland__state.wl_surface);
        wayland__state.xdg_toplevel = wayland_xdg_surface_get_toplevel(fd, wayland__state.xdg_surface);
        wayland_wl_surface_commit(fd, wayland__state.wl_surface);
      }

      if (wayland__state.wl_callback.frame == 0 && wayland__state.wl_surface != 0) {
        wayland__state.wl_callback.frame = wayland_wl_surface_frame(fd, wayland__state.wl_surface);
      }

      if (wayland__state.wl_seat != 0 && wayland__state.wl_keyboard == 0 && wayland__state.wl_pointer == 0) {
        wayland__state.wl_keyboard = wayland_wl_seat_get_keyboard(fd, wayland__state.wl_seat);
        wayland__state.wl_pointer = wayland_wl_seat_get_pointer(fd, wayland__state.wl_seat);
      }

    } break;
    case(EVENT_WL_DISPLAY_ERROR): {
      u32 target_object = wayland__u32_from_msg(msg, &msg_size);
      u32 error_code = wayland__u32_from_msg(msg, &msg_size);
      wayland_str_t error = {0};
      wayland__str_from_msg(msg, &error, &msg_size);
      wayland__log_debug("fatal error: target_object_id=%u code=%u error=%.*s\n",
            target_object, error_code, (int)error.size, error.str);
      exit(EINVAL);
    } break;
    case(EVENT_WL_DISPLAY_DELETE_ID): {
      u32 id = wayland__u32_from_msg(msg, &msg_size);
      wayland__free_id(id);
      wayland__log_debug("<- wl_display@%u.delete_id: id=%d\n", wayland_display_object_id, id);
    } break;
    case(EVENT_WL_SHM_FORMAT): {
      u32 format = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_shm: format=%#x\n", format);
    } break;
    case(EVENT_WL_BUFFER_RELEASE): {
      wayland__state.buffer_release = true;
      wayland__log_debug("<- wl_buffer@%u.release\n", wayland__state.wl_buffer);
    } break;
    case(EVENT_XDG_WM_BASE_PING): {
      u32 ping = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- xdg_wm_base@%u.ping: ping=%u\n", wayland__state.xdg_wm_base, ping);
      wayland_xdg_wm_base_pong(fd, wayland__state.xdg_wm_base, ping);
    } break;
    case(EVENT_XDG_TOPLEVEL_CONFIGURE): {
      u32 width = wayland__u32_from_msg(msg, &msg_size);
      u32 height = wayland__u32_from_msg(msg, &msg_size);
      wayland_str_t array;
      wayland__str_from_msg(msg, &array, &msg_size);

      wayland__log_debug("<- xdg_toplevel@%u.configure: w=%u h=%u wayland__states[%u]\n",
           wayland__state.xdg_toplevel, width, height, array.size);

      if(width != 0 && height != 0 && width != wayland__state.w && height != wayland__state.h) {
        wayland__state.resize_request.w = width;
        wayland__state.resize_request.h = height;
        wayland__state.resize_request.pending = true;
      }

    } break;
    case(EVENT_XDG_SURFACE_CONFIGURE): {
      u32 configure = wayland__u32_from_msg(msg, &msg_size);
      wayland_zxdg_toplevel_decoration_set_mode(fd, wayland__state.zxdg_toplevel_decoration, 2);

      wayland_xdg_surface_ack_configure(fd, wayland__state.xdg_surface, configure);
      if(wayland__state.resize_request.pending || wayland__state.resize_request.init) {
        if(!wayland__state.resize_request.init) {
          wayland__state.w = wayland__state.resize_request.w;
          wayland__state.h = wayland__state.resize_request.h;
          wayland__state.resize_request.pending = false;

          wayland_xdg_surface_set_window_geometry(fd, wayland__state.xdg_surface, 0, 0, wayland__state.w, wayland__state.h);

        }

        // TODO: This actually belongs into XDG_TOPLEVEL_CONFIGURE
        wayland_new_buffer(fd, &wayland__state);

        wayland__state.buffer_release = false;
        wayland__state.resize_request.init = false;
      }
      wayland__log_debug("<- xdg_surface@%u.configure: configure=%u\n", wayland__state.xdg_surface, configure);
    } break;
    case(EVENT_XDG_TOPLEVEL_CLOSE): {
      wayland__log_debug("<- xdg_toplevel@%u.close\n", wayland__state.xdg_toplevel);
      exit(0);
    } break;
    case(EVENT_XDG_TOPLEVEL_WM_CAPABILITIES): {
      wayland_str_t array;
      wayland__str_from_msg(msg, &array, &msg_size);
      wayland__log_debug("<- xdg_toplevel@%u.wm_capabilities\n", wayland__state.xdg_toplevel);
    } break;
    case(EVENT_WL_SURFACE_PREFFERED_BUFFER_SCALE): {
      u32 factor = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_surface@%u.preffered_buffer_scale: factor=%d\n", wayland__state.wl_surface, factor);
    } break;
    case(EVENT_WL_SURFACE_PREFFERED_BUFFER_TRANSFORM): {
      u32 transform = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_surface@%u.preffered_buffer_transform: transform=%d\n", wayland__state.wl_surface, transform);
    } break;
    case(EVENT_WL_CALLBACK_FRAME_DONE): {
      u32 time = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_callback(frame)@%u.done: time=%d\n", wayland__state.wl_callback.frame, time);
      wayland__state.wl_callback.frame = 0;

      if (wayland__state.wl_callback.frame == 0 && wayland__state.wl_surface != 0) {
        wayland__state.wl_callback.frame = wayland_wl_surface_frame(fd, wayland__state.wl_surface);
      }

      // Apparently the proper way of handeling this
      // if (wayland__state.buffer_release) {
        wayland_new_buffer(fd, &wayland__state);

        wayland__state.buffer_release = false;

      // }
    } break;
    case(EVENT_WL_CALLBACK_SYNC_DONE): {
      u32 trash = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_callback(sync)@%u.done: ub=%d\n", wayland__state.wl_callback.sync, trash);
      wayland__state.wl_callback.sync = 0;
    } break;
    case(EVENT_WL_SEAT_NAME): {
      wayland_str_t seat_name = {0};
      wayland__str_from_msg(msg, &seat_name, &msg_size);
      wayland__log_debug("<- wl_seat@%u.name: name=%.*s\n", wayland__state.wl_seat, seat_name.size, seat_name.str);
    } break;
    case(EVENT_WL_SEAT_CAPABILITIES): {
      u32 capabilities = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_seat@%u.capabilities: capabilities=%u\n", wayland__state.wl_seat, capabilities);
    } break;
    case(EVENT_WL_KEYBOARD_KEYMAP): {
      // Pass for now, require fd action
      wayland__log_debug("<- wl_keyboard@%u.keymap: \n", wayland__state.wl_keyboard);
    } break;
    case(EVENT_WL_KEYBOARD_ENTER): {
      u32 serial = wayland__u32_from_msg(msg, &msg_size);
      u32 surface = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_keyboard@%u.enter: serial=%u wl_surface=%u\n", wayland__state.wl_keyboard, serial, surface);
    } break;
    case(EVENT_WL_KEYBOARD_LEAVE): {
      u32 serial = wayland__u32_from_msg(msg, &msg_size);
      u32 surface = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_keyboard@%u.leave: serial=%u wl_surface=%u\n", wayland__state.wl_keyboard, serial, surface);
    } break;
    case(EVENT_WL_KEYBOARD_KEY): {
      u32 serial = wayland__u32_from_msg(msg, &msg_size);
      u32 time = wayland__u32_from_msg(msg, &msg_size);
      u32 key = wayland__u32_from_msg(msg, &msg_size);
      u32 state = wayland__u32_from_msg(msg, &msg_size);
      if(state == 0) {
        wayland__state.current_key = key;
      }
      // else {
      //   wayland__state.current_key = 0;
      // }
      wayland__log_debug("<- wl_keyboard@%u.key: serial=%u time=%u key=%u state=%u\n", wayland__state.wl_keyboard, serial, time, key, state);
    } break;
    case(EVENT_WL_KEYBOARD_MODIFIERS): {
      wayland__log_debug("<- wl_keyboard@%u.modifiers: \n", wayland__state.wl_keyboard);
    } break;
    case(EVENT_WL_KEYBOARD_REPEAT_INFO): {
      wayland__log_debug("<- wl_keyboard@%u.repeat_info: \n", wayland__state.wl_keyboard);
    } break;
    case(EVENT_WL_POINTER_ENTER): {
      u32 serial = wayland__u32_from_msg(msg, &msg_size);
      u32 surface = wayland__u32_from_msg(msg, &msg_size);
      u32 x = wayland__u32_from_msg(msg, &msg_size);
      u32 y = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_pointer@%u.enter: serial=%u wl_surface=%u x=%u y=%u\n", wayland__state.wl_pointer, serial, surface, x, y);
    } break;
    case(EVENT_WL_POINTER_LEAVE): {
      u32 serial = wayland__u32_from_msg(msg, &msg_size);
      u32 surface = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_pointer@%u.leave: serial=%u wl_surface=%u\n", wayland__state.wl_pointer, serial, surface);
    } break;
    case(EVENT_WL_POINTER_MOTION): {
      u32 time = wayland__u32_from_msg(msg, &msg_size);
      u32 ux = wayland__u32_from_msg(msg, &msg_size);
      u32 uy = wayland__u32_from_msg(msg, &msg_size);
      /* union conversion { f64 d; u32 i; };
      union conversion cx = { .i = ((1023L + 44L) << 52) + (1L << 51) + ux };
      union conversion cy = { .i = ((1023L + 44L) << 52) + (1L << 51) + uy };
      f64 x = (cx.d - (3L << 43));
      f64 y = (cy.d - (3L << 43)); */
      f64 x = (f64)ux * 1.0f / 256.0f;
      f64 y = (f64)uy * 1.0f / 256.0f;
      wayland__state.mouse.x = x;
      wayland__state.mouse.y = y;
      wayland__log_debug("<- wl_pointer@%u.motion: time=%u x=%f y=%f\n", wayland__state.wl_pointer, time, x, y);
    } break;
    case(EVENT_WL_POINTER_BUTTON): {
      u32 serial = wayland__u32_from_msg(msg, &msg_size);
      u32 time = wayland__u32_from_msg(msg, &msg_size);
      u32 button = wayland__u32_from_msg(msg, &msg_size);
      u32 state = wayland__u32_from_msg(msg, &msg_size);
      if(state == 0) {
        wayland__state.mouse.button = button;
      }
      // else {
      //   wayland__state.mouse.button = 0;
      // }
      wayland__log_debug("<- wl_pointer@%u.button: serial=%u time=%u button=%u state=%u\n", wayland__state.wl_pointer, serial, time, button, state);
    } break;
    case(EVENT_WL_POINTER_AXIS): {
      u32 time = wayland__u32_from_msg(msg, &msg_size);
      u32 axis = wayland__u32_from_msg(msg, &msg_size);
      u32 value = wayland__u32_from_msg(msg, &msg_size);
      wayland__log_debug("<- wl_pointer@%u.axis: time=%u axis=%u value=%u\n", wayland__state.wl_pointer, time, axis, value);
    } break;
    case(EVENT_WL_POINTER_FRAME): {
      wayland__log_debug("<- wl_pointer@%u.frame: \n", wayland__state.wl_pointer);
    } break;
    default: {
      wayland__log_debug("object=%u opcode=%u msg_len=%hu\n", object, opcode, msg.size);
      // wayland__assert(0 && "todo");
    } break;

  }
}

typedef u32 WM_Window;
typedef u32 WM_Key;

#define WM_KEY_E 18
#define WM_KEY_D 32

typedef struct Vec2 Vec2;
struct Vec2 {
  u32 x;
  u32 y;
};

typedef enum WM_WindowState WM_WindowState;
enum WM_WindowState {
  WM_WindowState_Fullscreen,
  WM_WindowState_Borderless,
  WM_WindowState_Windowed,
};

typedef struct WM_Event WM_Event;
struct WM_Event {
  wayland_message_t msg;
  wayland_event_t type;
};

function void *wm_get_buffer(WM_Window) {
  wayland__state.new_buffer = calloc(sizeof(u32), wayland__state.shm_pool_size);
  return wayland__state.new_buffer;
}

function void wm_window_swap_buffer(WM_Window window) {
  MemoryCopy(wayland__state.shm_pool_data, wayland__state.new_buffer, wayland__state.shm_pool_size);
  free(wayland__state.new_buffer);

  if(wayland__state.wl_buffer) {
    wayland_wl_surface_attach(window, wayland__state.wl_surface, wayland__state.wl_buffer, 0, 0);
    wayland_wl_surface_damage(window, wayland__state.wl_surface, 0, 0, wayland__state.w, wayland__state.h);
    wayland_wl_surface_commit(window, wayland__state.wl_surface);
  }

  wayland__state.mouse.button = 0;
  wayland__state.current_key = 0;
}

function void wm_handle_event(WM_Window window, WM_Event event) {
  wayland_handle_event(window, event.type, event.msg);
}

function bool wm_get_event(WM_Window window, WM_Event *event) {
  bool event_left = wayland_get_message(window, &(event->msg));
  if(event_left) event->type = wayland_get_event(event->msg);
  return event_left;
}

function WM_Window wm_window_open(Vec2 dim, char* title) {
  int fd = wayland_wl_display_connect();

  wayland_wl_display_get_registry(fd);
  wayland__state.w = dim.x;
  wayland__state.h = dim.y;
  wayland__state.stride = wayland__state.w * wayland_color_channels;

  // Single buffering.
  wayland__state.shm_pool_size = wayland__state.h * wayland__state.stride;
  wayland__state.shm_fd = wayland__create_shm_fd(wayland__state.shm_pool_size);
  wayland__state.shm_pool_data = wayland__create_shm_data(wayland__state.shm_fd, wayland__state.shm_pool_size);

  return fd;
}

function bool wm_key_down(WM_Key key) {
  bool rv = wayland__state.current_key == key;
  return rv;
}

function bool wm_mouse_get_btn(WM_Key key) {
  bool rv = wayland__state.mouse.button == key;
  return rv;
}

function Vec2 wm_mouse_get_pos() {
  return (Vec2){ wayland__state.mouse.x, wayland__state.mouse.y };
}

function Vec2 wm_get_dim() {
  return (Vec2) { wayland__state.w, wayland__state.h };
}

// Linear Algebra
function int32_t la_dot_product_vec2(Vec2 a, Vec2 b) {
    return a.x * b.x + a.y * b.y;
}

function Vec2 la_orthogonal_vec2(Vec2 a) {
    return (Vec2) {a.y, -a.x};
}

// Render Lib
typedef struct RL_Pixel RL_Pixel;
struct RL_Pixel {
  u8 b;
  u8 g;
  u8 r;
  u8 x;
};

typedef struct RL_Canvas RL_Canvas;
struct RL_Canvas {
  RL_Pixel *buffer;
  Vec2 dim;
};

function void rl_draw_point(RL_Canvas canvas, Vec2 p, RL_Pixel color) {
  size_t index = Clamp(0, p.x + p.y * canvas.dim.x, canvas.dim.x * canvas.dim.y);
  canvas.buffer[index] = color;
}

function bool rl__point_on_right_side_of_line(Vec2 a, Vec2 b, Vec2 p) {
  Vec2 ap = { p.x - a.x, p.y - a.y };
  Vec2 ab = { b.x - a.x, b.y - a.y };
  ab = la_orthogonal_vec2(ab);
  return la_dot_product_vec2(ap, ab) >= 0;
}

function bool rl__point_in_triangle(Vec2 a, Vec2 b, Vec2 c, Vec2 p) {
  bool ab = rl__point_on_right_side_of_line(a, b, p);
  bool bc = rl__point_on_right_side_of_line(b, c, p);
  bool ca = rl__point_on_right_side_of_line(c, a, p);
  return ab == bc && bc == ca;
}

function void rl_draw_triangle(RL_Canvas canvas, Vec2 p1, Vec2 p2, Vec2 p3, RL_Pixel color) {
  s32 x_max = Max(p1.x, Max(p2.x, p3.x));
  s32 x_min = Min(p1.x, Min(p2.x, p3.x));
  s32 y_max = Max(p1.y, Max(p2.y, p3.y));
  s32 y_min = Min(p1.y, Min(p2.y, p3.y));

  s32 x_start = Clamp(0, x_min, canvas.dim.x);
  s32 x_end   = Clamp(0, x_max, canvas.dim.x);
  s32 y_start = Clamp(0, y_min, canvas.dim.y);
  s32 y_end   = Clamp(0, y_max, canvas.dim.y);

  for(size_t x_pos = x_start; x_pos < x_end; x_pos++) {
    for(size_t y_pos = y_start; y_pos < y_end; y_pos++) {
      Vec2 p = {x_pos, y_pos};
      if(rl__point_in_triangle(p1, p2, p3, p)) {
        rl_draw_point(canvas, p, color);
      }
    }
  }
}

function void rl_draw_rect(RL_Canvas canvas, Vec2 p, Vec2 s, RL_Pixel color) {
  Vec2 p1 = { p.x, p.y };
  Vec2 p2 = { p.x + s.x, p.y };
  Vec2 p3 = { p.x, p.y + s.y };
  Vec2 p4 = { p.x + s.x , p.y + s.y };
  rl_draw_triangle(canvas, p1, p2, p3, color);
  rl_draw_triangle(canvas, p2, p3, p4, color);
}

function void rl_draw_line(RL_Canvas canvas, Vec2 p1, Vec2 p2, RL_Pixel color) {
  s32 dx = Abs(p2.x - p1.x);
  s32 dy = -Abs(p2.y - p1.y);
  s8  sx = p1.x < p2.x ? 1 : -1;
  s8  sy = p1.y < p2.y ? 1 : -1;
  s32 error = dx + dy;

  while(true) {
    rl_draw_point(canvas, p1, color);
    s32 e2 = 2 * error;
    if(e2 >= dy) {
      if(p1.x == p2.x) break;
      error += dy;
      p1.x += sx;
    }
    if(e2 <= dx) {
      if(p1.y == p2.y) break;
      error += dx;
      p1.y += sy;
    }
  }
}

/* Usage
#define TILE_SIZE 25

int main() {
  Vec2 dim = { 1600, 900 };
  WM_Window window = wm_window_open(dim, "Title");

  size_t frame = 0;
  bool quit = false;
  while (!quit) {
    WM_Event event = {0};
    wayland_poll(window);
    while(wm_get_event(window, &event)) {
      wm_handle_event(window, event);
    }

    dim = wm_get_dim();

    RL_Canvas canvas = {
      .buffer = wm_get_buffer(window),
      .dim = dim,
    };

    RL_Pixel color = {0};
    if(wm_key_down(WM_KEY_E)) {
      RL_Pixel white = { 200, 200, 200, 0 };
      MemoryCopyStruct(&color, &white);
    } else {
      RL_Pixel darkgray = { 65, 65, 65, 0 };
      MemoryCopyStruct(&color, &darkgray);
    }

    for(size_t tile = 0; tile < dim.x / TILE_SIZE; tile++) {
      Vec2 p1 = { TILE_SIZE * tile, 0 };
      Vec2 p2 = { TILE_SIZE * tile, dim.y };
      rl_draw_line(canvas, p1, p2, color);
    }
    for(size_t tile = 0; tile < dim.y / TILE_SIZE; tile++) {
      Vec2 p1 = { 0, TILE_SIZE * tile };
      Vec2 p2 = { dim.x, TILE_SIZE * tile };
      rl_draw_line(canvas, p1, p2, color);
    }

    wm_window_swap_buffer(window);

    wayland__log_debug("--- Frame ---\n");
    struct timespec ts = { .tv_nsec = 10 * 1000 * 1000 };
    nanosleep(&ts, NULL);
    frame++;
  }
}
*/
