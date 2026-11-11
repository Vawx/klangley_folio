#include "bt_ozz_from_file.h"

#include "ozz/base/log.h"
#include "ozz/base/io/stream.h"
#include "ozz/base/io/archive.h"
#include "ozz/animation/runtime/skeleton.h"

#include "ozz/animation/offline/animation_builder.h"
#include "ozz/animation/offline/raw_animation.h"
#include "ozz/animation/runtime/animation.h"

#include <cstdlib>
#include <string.h>

#include "../bt_array.h"

typedef enum bt_ozz_internal_file_type {
    BT_OZZ_INTERNAL_FILE_TYPE_NONE,
    BT_OZZ_INTERNAL_FILE_TYPE_SKELETON,
    BT_OZZ_INTERNAL_FILE_TYPE_ANIMATION,
} bt_ozz_internal_file_type;

static bt_ozz_internal_file_type bt_ozz_internal_from_file_import(const char *path) {
    ozz::io::File file(path, "rb");
    if(!file.opened()) {
        ozz::log::Err() << "Cannot open file " << path << "." << std::endl;
        return BT_OZZ_INTERNAL_FILE_TYPE_NONE;
    }

    ozz::io::IArchive archive(&file);

    bool is_skeleton = archive.TestTag<ozz::animation::Skeleton>();
    bool is_animation = archive.TestTag<ozz::animation::Animation>();

    if(!is_skeleton && !is_animation) {
        ozz::log::Err() << "bt ozz animation/skeleton archive doesn't contain the expected object type." << std::endl;
        return BT_OZZ_INTERNAL_FILE_TYPE_NONE;
    }

    if(is_skeleton) {
        ozz::animation::Skeleton skeleton;
        archive >> skeleton;
        return BT_OZZ_INTERNAL_FILE_TYPE_SKELETON;
    }

    if(is_animation) {
        ozz::animation::Animation animation;
        archive >> animation;
        return BT_OZZ_INTERNAL_FILE_TYPE_ANIMATION;
    }

    return BT_OZZ_INTERNAL_FILE_TYPE_NONE;
}

#ifdef __cplusplus
extern "C" {
#endif

bt_bool_t bt_ozz_from_file_skeleton(const char *path) {
    bt_bool_t result = {};
    result.v = bt_false;

    bt_ozz_internal_file_type type = bt_ozz_internal_from_file_import(path);
    if(type != BT_OZZ_INTERNAL_FILE_TYPE_SKELETON) {
        // invalid skeleton
        if(type == BT_OZZ_INTERNAL_FILE_TYPE_ANIMATION) {
            memcpy((u8*)result.reason, (u8*)"animation as skeleton", 21);
        } else {
            memcpy((u8*)result.reason, (u8*)"invalid type as skeleton", 24);
        }
    }
    result.v = bt_true;
    return result;
}

bt_bool_t bt_ozz_from_file_animation(const char *path) {
    bt_bool_t result = {};
    result.v = bt_false;

    bt_ozz_internal_file_type type = bt_ozz_internal_from_file_import(path);
    if(type != BT_OZZ_INTERNAL_FILE_TYPE_ANIMATION) {
        // invalid animation 
        if(type == BT_OZZ_INTERNAL_FILE_TYPE_SKELETON) {
            memcpy((u8*)result.reason, (u8*)"skeleton as animation", 21);
        } else {
            memcpy((u8*)result.reason, (u8*)"invalid type as animation", 25);
        }
        return result;
    }

    result.v = bt_true;
    return result;
}

#ifdef __cplusplus
}
#endif
