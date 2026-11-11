#if !defined(_BT_VERSION_H_)
#define _BT_VERSION_H_

// api
// get the current version as a string
extern const char *bt_version_get_as_string();

// make a string up of any version. see bt_version.c for how it works
extern const char *bt_version_get_fake_string(u32 ml, u32 mr, u32 mil, u32 mir, u32 tenth, u32 hundred, u32 thousand, u32 ten_thousanth);

// returns the current version id.
// this is the sum of all version values
// its used for seeding uuids so versions match assets
extern const u32 bt_version_get_id();

// returns a value that would be representative of the version
// this is handy for things like looking forward and backward in assets
// or checking old / new versions of assets
extern const u32 bt_version_get_fake_id(u32 ml, u32 mr, u32 mil, u32 mir, u32 tenth, u32 hundred, u32 thousand, u32 ten_thousanth);
#endif