// Optional host exports. Resolve by name on the running executable. These do
// not extend RmHostApi or change the v17 ABI. Do not link them unconditionally.
#pragma once
#include <stdint.h>

typedef struct {
    uint32_t size, version;  // caller supplies sizeof(RmGuestArenaStats), 1
    uint32_t live_bytes, live_blocks;
    uint32_t reusable_bytes, free_blocks, largest_free;
} RmGuestArenaStats;

// Snapshot of the Runtime Mods arena only, not HLE headroom or GPU memory.
// Returns 0 on success. Unsupported versions / short buffers are left alone.
typedef int (*RmNativeGuestArenaStatsFn)(RmGuestArenaStats *stats);

// MHRelink/MHGUXX-Relink 4f3d6fa1, runtime/mod_native.h (MulanPSL-2.0).
// The upstream typed call and the old experimental raw call share a name.
enum { RM_GUEST_U32 = 1, RM_GUEST_F32 = 2, RM_GUEST_F64 = 3 };
typedef struct {
    uint32_t kind, reserved;
    union { uint32_t u32; float f32; double f64; } value;
} RmGuestArg;
typedef struct {
    uint32_t size, version, addr, argc;
    const RmGuestArg *args;
    uint32_t r0, reserved;
} RmGuestCall;
typedef int (*RmGuestCallExFn)(const RmHostApi *, RmGuestCall *);

// Optional native-to-native interfaces. Game thread only. The provider owns
// the returned immutable table. Consume immediately, never retain on unload.
typedef struct {
    uint32_t size, version;  // sizeof(RmInterfaceQuery), 1
    const char *mod_id, *name;
    uint32_t abi, min_size;  // requested provider ABI and table prefix
} RmInterfaceQuery;
typedef struct { uint32_t size, abi; } RmInterfaceHeader;
typedef const RmInterfaceHeader *(*RmNativeQueryInterfaceFn)(const RmInterfaceQuery *query);
// Optional provider export: rmod_query_interface. Return NULL if unsupported.
typedef const RmInterfaceHeader *(*RmProviderQueryFn)(const char *name, uint32_t abi);
