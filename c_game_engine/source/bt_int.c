#include "bt_int_shared_types.h"
#include "bt_version.h"
#include "bt_assert.h"
#include "bt_array.h"

#include "uuid4/uuid4.c"

typedef struct bt_int_uuid_state_t {
    UUID4_STATE_T state;
    u64 iseed;
} bt_int_uuid_state_t;

static bt_int_uuid_state_t bt_uuid_state;

void bt_int_uuid_init() {
    static u8 init = 0;
    if(init == 0) {
        bt_uuid_state.iseed = ((u64)"life is hard. but, it's ok to cry.") / 1988 + bt_version_get_id();
        UUID4_STATE_T state = (UUID4_STATE_T)&bt_uuid_state.iseed;
        uuid4_seed(&state);
        init = 1;
    }
}

bt_int_uuid_t bt_int_uuid_make() {
    bt_int_uuid_t result = {0};
    uuid4_gen(&bt_uuid_state.state, &result.uuid4);
    return result;
}

const char *bt_int_uuid_to_string(bt_int_uuid_t *in) {
    static char buffer[UUID4_STR_BUFFER_SIZE];
    bt_memset(buffer, 0, UUID4_STR_BUFFER_SIZE);
    if(uuid4_to_s(in->uuid4, buffer, sizeof(buffer))) {
        return buffer;
    }
    return NULL;
}

bt_bool bt_int_uuid_is_valid(bt_int_uuid_t *in) {
    if(in == NULL) return bt_false;

    return in->uuid > 0 ? bt_true : bt_false;
}

bt_bool bt_int_uuid_is_equal(bt_int_uuid_t *l, bt_int_uuid_t *r) {
    if(bt_int_uuid_is_valid(l) == bt_false || bt_int_uuid_is_valid(r) == bt_false) {
        return bt_false;
    }

    // uuid4 data layout
    // UNION: size 64 bits
    // -- 
    // uint8_t  bytes[16];
    // uint32_t dwords[4];
    // uint64_t qwords[2];
    // --

    // if all these match, we are good as dwords and qwords are unioned with them
    for(int i = 0; i < arr_count(l->uuid4.bytes); ++i) {
        if(l->uuid4.bytes[i] != r->uuid4.bytes[i]) {
            return bt_false;
        }
    }

    return bt_true;
}

void bt_int_uuid_increment_instance_count(bt_int_uuid_t *id) {
    ++id->instance_count;
    LOG_TELL("adding instance count:[%d] to uuid[%s/%d]", id->instance_count, bt_int_uuid_to_string(id), id->uuid);
}

const u16 bt_int_uuid_instance_count(const bt_int_uuid_t *id) {
    return id->instance_count;
}
