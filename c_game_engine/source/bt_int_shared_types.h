#if !defined(_BT_INT_SHARED_TYPES_H_)
#define _BT_INT_SHARED_TYPES_H_

#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;

typedef float r32;
typedef double r64;

typedef enum bt_bool {
    bt_false = 0,
    bt_true = 1,
} bt_bool;

typedef struct bt_bool_t {
    bt_bool v;
    char reason[32];
} bt_bool_t;

// uuid
#include "uuid4/uuid4.h"

typedef struct bt_int_uuid_t {
    union {
        // uuid4 has actual uuid data
        UUID4_T uuid4;
        // not a reliable value for/from "random"
        u64 uuid;
    };
    // uuid's are unique and constant to version
    // this helps govern instances referencing this id
    // such as a static mesh used mutliple times. it all has the same
    // uuid but needs a unique instance id as well.
    u16 instance_count;
} bt_int_uuid_t;

#define kilobytes(n)  (((u64)(n)) << 10)
#define megabytes(n)  (((u64)(n)) << 20)
#define gigabytes(n)  (((u64)(n)) << 30)
#define terabytes(n)  (((u64)(n)) << 40)

#define thousand(n)   ((n)*1000)
#define million(n)    ((n)*1000000)
#define billion(n)    ((n)*1000000000)

#define arr_count(arr) (sizeof(arr) / sizeof((arr)[0]))

#endif