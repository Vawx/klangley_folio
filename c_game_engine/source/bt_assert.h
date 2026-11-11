/* date = August 5th 2026 11:11 pm */

#ifndef BT_ASSERT_H
#define BT_ASSERT_H

#include "bt_int.h"
#include <stdarg.h>

#define LOG_SEVERITY_TELL       0
#define LOG_SEVERITY_YELL       1
#define LOG_SEVERITY_PANIC      2
#define LOG_SEVERITY_SHUTDOWN   3

extern void bt_log_store_output(u8 severity, bt_bool store_log, const char *file, const u32 line, const char *str, ...);

#define LOG_TELL(str, ...)     bt_log_store_output(LOG_SEVERITY_TELL, bt_false, __FILE__, __LINE__, str, ##__VA_ARGS__) // general notice
#define LOG_YELL(str, ...)     bt_log_store_output(LOG_SEVERITY_YELL, bt_false, __FILE__, __LINE__, str, ##__VA_ARGS__) // warning notice
#define LOG_PANIC(str, ...)    bt_log_store_output(LOG_SEVERITY_PANIC, bt_false, __FILE__, __LINE__, str, ##__VA_ARGS__) // like a __debugbreak() or ensure()
#define LOG_SHUTDOWN(str, ...) bt_log_store_output(LOG_SEVERITY_SHUTDOWN, bt_false, __FILE__, __LINE__, str, ##__VA_ARGS__) // assert crash

#define BT_ASSERT_BREAK() (*(int*)0 = 0xABCD)
#define BT_STMNT(s) do{s}while(0)
#define BT_ASSERT(cond) BT_STMNT(if(!(cond)){BT_ASSERT_BREAK();}) // forced crash / assert

extern void bt_logger_init();
extern void bt_logger_shutdown();
extern bt_bool bt_logger_requests_quit();

#endif //BT_ASSERT_H
