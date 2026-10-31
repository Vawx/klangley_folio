
/*
====================================================================================================================================
written in 2026 by kyle langley as a portfolio piece, exploring language design, interpreters, and compilers

Copyright <2026> <KYLE LANGLEY>
Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files 
(the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, 
publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, 
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, 
INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. 
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, 
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE 
USE OR OTHER DEALINGS IN THE SOFTWARE.
====================================================================================================================================
*/

#if !defined(_K_LANG_ASSERT_H_)
#define _K_LANG_ASSERT_H_

#include "k_lang_int.h"
#include <stdarg.h>

#define LOG_SEVERITY_TELL       0
#define LOG_SEVERITY_YELL       1
#define LOG_SEVERITY_PANIC      2
#define LOG_SEVERITY_SHUTDOWN   3

extern void k_lang_log_store_output(u8 severity, boolean store_log, const char *file, const u32 line, const char *str, ...);

#define LOG_TELL(str, ...)     k_lang_log_store_output(LOG_SEVERITY_TELL, k_false, __FILE__, __LINE__, str, ##__VA_ARGS__) // general notice
#define LOG_YELL(str, ...)     k_lang_log_store_output(LOG_SEVERITY_YELL, k_false, __FILE__, __LINE__, str, ##__VA_ARGS__) // warning notice
#define LOG_PANIC(str, ...)    k_lang_log_store_output(LOG_SEVERITY_PANIC, k_false, __FILE__, __LINE__, str, ##__VA_ARGS__) // like a __debugbreak() or ensure()
#define LOG_SHUTDOWN(str, ...) k_lang_log_store_output(LOG_SEVERITY_SHUTDOWN, k_false, __FILE__, __LINE__, str, ##__VA_ARGS__) // assert crash

#define BT_ASSERT_BREAK() (*(int*)0 = 0xABCD)
#define BT_STMNT(s) do{s}while(0)
#define BT_ASSERT(cond) BT_STMNT(if(!(cond)){BT_ASSERT_BREAK();}) // forced crash / assert

extern void k_lang_logger_init();
extern void k_lang_logger_shutdown();
extern boolean k_lang_logger_requests_quit();

#endif 
