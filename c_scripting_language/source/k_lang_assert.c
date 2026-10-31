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

#include "k_lang_int.h"
#include "k_lang_platform_flags.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_DEFINE
#include "stb/deprecated/stb.h"

#define STB_SPRINTF_IMPLEMENTATION
#include "stb/deprecated/stb_sprintf.h"

#define K_LANG_ASSERT_BREAK() (*(int*)0 = 0xABCD)
#define K_LANG_STMNT(s) do{s}while(0)
#define K_LANG_ASSERT(cond) K_LANG_STMNT(if(!(cond)){K_LANG_ASSERT_BREAK();}) // forced crash / assert

typedef enum k_lang_log_severity {
	LOG_TELL,
	LOG_YELL,
	LOG_PANIC,
	LOG_SHUTDOWN,
	LOG_COUNT,
} k_lang_log_severity;

void k_lang_log_store_output(u8 severity, boolean store_log, const char *file, const u32 line, const char *str, ...);
#define LOG_TELL(str, ...) k_lang_log_store_output(LOG_TELL, k_false, __FILE__, __LINE__, str, ##__VA_ARGS__)
#define LOG_YELL(str, ...) k_lang_log_store_output(LOG_YELL, k_false, __FILE__, __LINE__, str, ##__VA_ARGS__)
#define LOG_PANIC(str, ...) k_lang_log_store_output(LOG_PANIC, k_false, __FILE__, __LINE__, str, ##__VA_ARGS__)
#define LOG_SHUTDOWN(str, ...) k_lang_log_store_output(LOG_SHUTDOWN, k_false, __FILE__, __LINE__, str, ##__VA_ARGS__)

const char *k_lang_log_severity_str[LOG_COUNT] = {
	"[TELL] : ",
	"[YELL] : ",
	"[PANIC] : ",
	"[SHUTDOWN] : ",
};

typedef struct k_lang_log_t {
	u8 *ptr;
	u32 len;
	k_lang_log_severity severity;
} k_lang_log_t;

static boolean logger_requests_quit;

#define K_LANG_LOGGER_MEMORY_RESERVE megabytes(10)
#define K_LANG_LOGGER_LOGS_COUNT     megabytes(1)

typedef struct logger_t {
	k_lang_log_t *logs;
	u32 log_idx;

	u8 *ptr;
	u32 ptr_idx;
} logger_t;

static logger_t logs;

static void k_lang_logger_shutdown();

static u32 k_lang_log_get_system_time_str(char *buffer, char *dest, u8 file_path_output) {
	u32 result_len = 0;
	#if defined(BT_WINDOWS)
	SYSTEMTIME st, lt;
	GetLocalTime(&lt);

	u8 hour = lt.wHour;
	if(hour > 12) hour -= 12;
	if(file_path_output) {
		stbsp_sprintf(buffer, "%02d_%02d_%02d__%02d_%02d_%02d", lt.wMonth, lt.wDay, lt.wYear, hour, lt.wMinute, lt.wSecond);
	} else {
		stbsp_sprintf(buffer, "[%02d/%02d/%02d - %02d:%02d:%02d] : ", lt.wMonth, lt.wDay, lt.wYear, hour, lt.wMinute, lt.wSecond);
	}
	result_len = strlen(buffer);

	memcpy(dest, buffer, result_len);
	#endif
	return result_len;
}

void k_lang_log_store_output(u8 severity, boolean store_log, const char *file, const u32 line, const char *str, ...) {
	//TODO check log_idx and ptr_idx for used. if used too much, flush to file and reset.
	// or, just always flush log to file as it comes in.

	// if at some point the logger has requested to close the program ignore logic
	if (logger_requests_quit) return;

	char *ttt = strstr(str, "\n");
	// this is enforced: no \n ending to strings
	// it messes with formatting
	// this could be handled better 
	if (ttt) {
		char buffer[255] = {0};
		char *ptr = &buffer[0];
		sprintf(ptr, "Invalid log. Contains null terminator. File %s @ line: %d", file, line);

		int len = MultiByteToWideChar(CP_ACP, 0, ptr, -1, NULL, 0);
		wchar_t wide_str[255];
		MultiByteToWideChar(CP_ACP, 0, ptr, -1, wide_str, len);

		MessageBox(
			NULL,
			wide_str,
			L"Logging Failed!",                                  // Window title
			MB_ICONERROR | MB_OK                                 // Red X icon + OK button
		);
		logger_requests_quit = k_true;
		return;
	}

	if (logs.log_idx + 1 > K_LANG_LOGGER_LOGS_COUNT || K_LANG_LOGGER_MEMORY_RESERVE - logs.ptr_idx < 255) {
		k_lang_logger_shutdown();
		__debugbreak();
		// out of space -- if you hit this, fix it.
	}

	k_lang_log_t *log = &logs.logs[logs.log_idx++]; // increment logs buffer

	log->severity = (k_lang_log_severity)severity;
	log->ptr = &logs.ptr[logs.ptr_idx];

	static char line_buffer[1024] = { 0 };
	memset(line_buffer, 0, 1024);
	char *ptr = &line_buffer[0];

	va_list args;
	va_start (args, str);
	vsprintf (ptr, str, args);
	va_end (args);

	log->len = stbsp_sprintf(log->ptr, "[%s][%d]: %s", file, line, ptr);
	logs.ptr_idx += log->len + 1;

	#if _WIN32
	const u8 colors[LOG_COUNT] = {7, 6, 12, 4}; // order of severity, starting with tell.

	HANDLE h_console = GetStdHandle(STD_OUTPUT_HANDLE);
	SetConsoleTextAttribute(h_console, colors[severity]);
	printf("%s\n", log->ptr);

	SetConsoleTextAttribute(h_console, 15); // reset console font colors
	#else
	printf("%s\n", log->ptr);
	#endif

	switch(severity) {
		case LOG_PANIC: {
			char buffer[255] = {0};
			char *ptr = &buffer[0];
			sprintf(ptr, "%s %s @ line: %d", log->ptr, file, line);

			int len = MultiByteToWideChar(CP_ACP, 0, ptr, -1, NULL, 0);
			wchar_t wide_str[255];
			MultiByteToWideChar(CP_ACP, 0, ptr, -1, wide_str, len);

			MessageBox(
				NULL,
				wide_str,
				L"K LANG Error!",                                            // Window title
				MB_ICONERROR | MB_OK                                 // Red X icon + OK button
			);
			__debugbreak();

			logger_requests_quit = k_true;
		} break;
		case LOG_SHUTDOWN: {
			__debugbreak();
		} break;
	}
} 

void k_lang_logger_init() {
	logs.ptr_idx = 0;
	#if defined(K_LANG_WIN32)
	logs.ptr = (u8*)VirtualAlloc(0, K_LANG_LOGGER_MEMORY_RESERVE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	memset(logs.ptr, ' ', K_LANG_LOGGER_MEMORY_RESERVE);
	logs.logs = (k_lang_log_t*)VirtualAlloc(0, sizeof(k_lang_log_t) * K_LANG_LOGGER_LOGS_COUNT,  MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	#else
	logs.ptr = (u8 *)malloc(K_LANG_LOGGER_MEMORY_RESERVE);
	logs.logs = (k_lang_log_t *)malloc(sizeof(k_lang_log_t) * BT_LOGGER_LOGS_COUNT);
	#endif
	LOG_TELL("logger enabled");
}

boolean k_lang_logger_requests_quit() {
	return logger_requests_quit;
}

void k_lang_logger_shutdown() {
	#if defined(K_LANG_WIN32) 
	VirtualFree(logs.ptr, 0, MEM_FREE | MEM_RELEASE);
	VirtualFree(logs.logs, 0, MEM_FREE | MEM_RELEASE);
	#else
	free(logs.ptr);
	free(logs.logs);
	#endif

	logger_requests_quit = k_true;
}


