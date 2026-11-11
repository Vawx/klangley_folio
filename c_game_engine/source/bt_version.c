#include "bt_int.h"

#include "stb/stb_sprintf.h"

// version description:
// visual (as string): "0.0.0001"

// eight 8-bit values for _version_ is 1 unsigned 64 bit integer (u64) of space
// this gives a version range of 0 to 18,446,744,073,709,551,616 (max 64 bit unsigned integer value)

static const u8 BT_MAJOR_VERSION_LEFT				= 0;
static const u8 BT_MAJOR_VERSION_RIGHT				= 0;

static const u8 BT_MINOR_VERSION_LEFT				= 0;
static const u8 BT_MINOR_VERSION_RIGHT				= 0;

static const u8 BT_ITERATION_VERSION_TENTH			= 0;
static const u8 BT_ITERATION_VERSION_HUNDREDTH		= 0;
static const u8 BT_ITERATION_VERSION_THOUSANTH		= 0;
static const u8 BT_ITERATION_VERSION_TEN_THOUSANTH	= 1;

// there is a _lot_ more that can be done with this
// as an example, the version can be represented as an array of u8's, or packed/unpacked into/from an u64
// each is useful... eventually

static const u32 bt_version_internal_calc_version_id(u32 ml, u32 mr, u32 mil, u32 mir, u32 tenth, u32 hundred, u32 thousand, u32 ten_thousand) {
	return ml + mr + mil + mir + tenth + hundred + thousand + ten_thousand;
}

static const char *bt_version_internal_get_string(u32 ml, u32 mr, u32 mil, u32 mir, u32 tenth, u32 hundred, u32 thousand, u32 ten_thousand) {
	// "00.00.0000"
	const char *str_template = "%d%d.%d%d.%d%d%d%d";
	static char buffer[32] = {0};

	stbsp_sprintf(buffer, str_template,
				  ml, mr,
				  mil, mir,
				  tenth, hundred, thousand, ten_thousand);
	return buffer;
}

// extern 

const char *bt_version_get_as_string() {
	return bt_version_internal_get_string( BT_MAJOR_VERSION_LEFT, BT_MAJOR_VERSION_RIGHT,
									BT_MINOR_VERSION_LEFT, BT_MINOR_VERSION_RIGHT,
									BT_ITERATION_VERSION_TENTH, BT_ITERATION_VERSION_HUNDREDTH, BT_ITERATION_VERSION_THOUSANTH, BT_ITERATION_VERSION_TEN_THOUSANTH);
}

const char *bt_version_get_fake_string(u32 ml, u32 mr, u32 mil, u32 mir, u32 tenth, u32 hundred, u32 thousand, u32 ten_thousand) {
	return bt_version_internal_get_string(ml, mr, mil, mir, tenth, hundred, thousand, ten_thousand);
}

const u32 bt_version_get_id() {
	return bt_version_internal_calc_version_id(BT_MAJOR_VERSION_LEFT, BT_MAJOR_VERSION_RIGHT, BT_MINOR_VERSION_LEFT, BT_MINOR_VERSION_RIGHT, BT_ITERATION_VERSION_TENTH, BT_ITERATION_VERSION_HUNDREDTH, BT_ITERATION_VERSION_THOUSANTH, BT_ITERATION_VERSION_TEN_THOUSANTH);
}

const u32 bt_version_get_fake_id(u32 ml, u32 mr, u32 mil, u32 mir, u32 tenth, u32 hundred, u32 thousand, u32 ten_thousand) {
	// same thing as how 
	return bt_version_internal_calc_version_id(ml, mr, mil, mir, tenth, hundred, thousand, ten_thousand);
}


