#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Internal to the Bot component. No DLL import or export. */
#define LR_API

/* Single owner thread, one outstanding creation and at most one local room
   per service. Tokens belong to this module. No platform account, lobby,
   callback, address layout or game function is part of the ABI. */
typedef struct LR_Service LR_Service;
typedef uint64_t LR_Ticket;
typedef uintptr_t LR_Ref;
/* Lobby attributes are copied on submission. user values are opaque signed
   filter fields, never player or account identifiers. Pass NULL to omit. */
typedef struct LR_Filters {
    char gamemap[64], gamemode[64];
    int32_t user[5];
} LR_Filters;
typedef struct LR_Request {
    LR_Ref session, player, client;   /* borrowed; no ownership transfer */
    uint32_t session_kind, capacity;  /* 4 v 4 */
    uint32_t admission_timeout_ms;
    const LR_Filters* filters;
} LR_Request;
typedef enum LR_EventKind {
    LR_NONE, LR_CREATED, LR_CLAIM, LR_ROSTER_READY, LR_CANCELLED,
    LR_REJECTED, LR_TIMED_OUT, LR_CLOSED, LR_FAULT
} LR_EventKind;
typedef struct LR_Event {
    LR_Ticket ticket;
    LR_EventKind kind;
    unsigned seat;            /* 0 for host, 1..7 for claim, 8 otherwise */
    LR_Ref player;            /* host on created, claimant on claim */
} LR_Event;
typedef enum LR_Phase { LR_TRAVEL, LR_PLAY, LR_FINISH, LR_REARM } LR_Phase;
typedef struct LR_Pair { LR_Ref player, client; } LR_Pair;

/* create() posts only. pump() returns 1 with at most one event, 0 if
   pending, -1 for a bad caller/ticket. All timeouts use monotonic time.
   The caller consumes events before returning to the next update. */
/* Open before registration. Attach exactly once to the same embedded player. */
LR_API LR_Service* lr_open(LR_Ref embedded);
LR_API int lr_bind_primary(LR_Service*, LR_Ref session, LR_Ref embedded, LR_Ref self);
LR_API int lr_owns_primary(LR_Service*, LR_Ref session, LR_Ref embedded, LR_Ref self);
LR_API int lr_dispose(LR_Service*);
LR_API LR_Ticket lr_create(LR_Service*,const LR_Request*);
LR_API int lr_pump(LR_Service*,LR_Ticket,LR_Event*);
LR_API int lr_filters(LR_Service*,LR_Ticket,LR_Filters* out);
LR_API int lr_offer(LR_Service*,LR_Ticket,unsigned seat,LR_Ref player);
/* Answer only the active claim. client=0 explicitly rejects admission. */
LR_API int lr_answer(LR_Service*,LR_Ticket,unsigned seat,LR_Ref descriptor,LR_Pair native_pair);
LR_API int lr_roster(LR_Service*,LR_Ticket,LR_Pair out[8]);
LR_API int lr_transition(LR_Service*,LR_Ticket,LR_Phase);
/* Payloads are opaque, never shared with the lifecycle control channel. */
typedef struct LR_Header { unsigned from,bytes,sequence; } LR_Header;
LR_API int lr_send(LR_Service*,LR_Ticket,unsigned from,unsigned to,const void*,unsigned bytes);
LR_API int lr_receive(LR_Service*,LR_Ticket,unsigned to,LR_Header*,void*,unsigned capacity);
LR_API int lr_close(LR_Service*,LR_Ticket);
#ifdef __cplusplus
}
#endif
