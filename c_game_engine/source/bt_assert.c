
#include "bt_int.h"
#include "bt_platform_flags.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_DEFINE
#include "stb/deprecated/stb.h"

#define STB_SPRINTF_IMPLEMENTATION
#include "stb/stb_sprintf.h"

// for hwnd / platform window handle
#include "sokol/sokol_app.h"

#define BT_ASSERT_BREAK() (*(int*)0 = 0xABCD)
#define BT_STMNT(s) do{s}while(0)
#define BT_ASSERT(cond) BT_STMNT(if(!(cond)){BT_ASSERT_BREAK();}) // forced crash / assert

typedef enum bt_log_severity {
    LOG_TELL,
    LOG_YELL,
    LOG_PANIC,
    LOG_SHUTDOWN,
    LOG_COUNT,
} bt_log_severity;

void bt_log_store_output(u8 severity, bt_bool store_log, const char *file, const u32 line, const char *str, ...);
#define LOG_TELL(str, ...) bt_log_store_output(LOG_TELL, bt_false, __FILE__, __LINE__, str, ##__VA_ARGS__)
#define LOG_YELL(str, ...) bt_log_store_output(LOG_YELL, bt_false, __FILE__, __LINE__, str, ##__VA_ARGS__)
#define LOG_PANIC(str, ...) bt_log_store_output(LOG_PANIC, bt_false, __FILE__, __LINE__, str, ##__VA_ARGS__)
#define LOG_SHUTDOWN(str, ...) bt_log_store_output(LOG_SHUTDOWN, bt_false, __FILE__, __LINE__, str, ##__VA_ARGS__)

const char *bt_log_severity_str[LOG_COUNT] = {
    "[TELL] : ",
    "[YELL] : ",
    "[PANIC] : ",
    "[SHUTDOWN] : ",
};

typedef struct bt_log_t {
    u8 *ptr;
    u32 len;
    bt_log_severity severity;
} bt_log_t;

static bt_bool logger_requests_quit;

#define BT_LOGGER_MEMORY_RESERVE megabytes(10)
#define BT_LOGGER_LOGS_COUNT     megabytes(1)

typedef struct logger_t {
    bt_log_t *logs;
    u32 log_idx;
    
    u8 *ptr;
    u32 ptr_idx;
} logger_t;

static logger_t logs;

static u32 bt_log_get_system_time_str(char *buffer, char *dest, u8 file_path_output) {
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

static void bt_internal_logger_shutdown() {

}

void bt_log_store_output(u8 severity, bt_bool store_log, const char *file, const u32 line, const char *str, ...) {
	//TODO check log_idx and ptr_idx for used. if used too much, flush to file and reset.
	// or, just always flush log to file as it comes in.
    
	// if at some point the logger has requested to close the program ignore logic
	if (logger_requests_quit) return;
    
	char *ttt = strstr(str, "\n");
	// this is enforced: no \n ending to strings
	// it messes with formatting
	// this could be handled better 
	if (ttt) {
		char buffer[255];
		char *ptr = &buffer[0];
		sprintf(ptr, "Invalid log. Contains null terminator. File %s @ line: %d", file, line);
        
		int len = MultiByteToWideChar(CP_ACP, 0, ptr, -1, NULL, 0);
		wchar_t wide_str[255];
		MultiByteToWideChar(CP_ACP, 0, ptr, -1, wide_str, len);
        
		MessageBox(
                   NULL,
                   wide_str,
                   L"Logging Failed!",                                            // Window title
                   MB_ICONERROR | MB_OK                                 // Red X icon + OK button
                   );
		logger_requests_quit = bt_true;
		return;
	}
    
	if (logs.log_idx + 1 > BT_LOGGER_LOGS_COUNT || BT_LOGGER_MEMORY_RESERVE - logs.ptr_idx < 255) {
		bt_internal_logger_shutdown();
		__debugbreak();
		// out of space -- if you hit this, fix it.
	}
        
    bt_log_t *log = &logs.logs[logs.log_idx++]; // increment logs buffer

	log->severity = (bt_log_severity)severity;
	log->ptr = &logs.ptr[logs.ptr_idx];

	static char line_buffer[1024] = { 0 };
	memset(line_buffer, 0, 1024);
	char *ptr = &line_buffer[0];

	va_list args;
	va_start (args, str);
	vsprintf (ptr, str, args);
	va_end (args);

	u64 fc = sapp_frame_count() + 1; // never zero

	u64 frames_over_1k = fc / 1000;
	u32 frames_remaining = fc % 1000;

	// file, line number, frames/1000.frames%1000, str
	log->len = stbsp_sprintf(log->ptr, "[%s][%d][%d.%d]: %s", file, line, frames_over_1k, frames_remaining, ptr);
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
			char buffer[255];
			char *ptr = &buffer[0];
			sprintf(ptr, "%s %s @ line: %d", log->ptr, file, line);

			int len = MultiByteToWideChar(CP_ACP, 0, ptr, -1, NULL, 0);
			wchar_t wide_str[255];
			MultiByteToWideChar(CP_ACP, 0, ptr, -1, wide_str, len);

			MessageBox(
				NULL,
				wide_str,
				L"BT Error!",                                            // Window title
				MB_ICONERROR | MB_OK                                 // Red X icon + OK button
			);
			__debugbreak();

			logger_requests_quit = bt_true;
		} break;
		case LOG_SHUTDOWN: {
			__debugbreak();
		} break;
	}
} 

void bt_logger_init() {
    logs.ptr_idx = 0;
#if defined(BT_WINDOWS)
    logs.ptr = (u8*)VirtualAlloc(0, BT_LOGGER_MEMORY_RESERVE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	memset(logs.ptr, ' ', BT_LOGGER_MEMORY_RESERVE);
    logs.logs = (bt_log_t*)VirtualAlloc(0, sizeof(bt_log_t) * BT_LOGGER_LOGS_COUNT,  MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#else
    logs.ptr = (u8 *)malloc(BT_LOGGER_MEMORY_RESERVE);
    logs.logs = (bt_log_t *)malloc(sizeof(bt_log_t) * BT_LOGGER_LOGS_COUNT);
#endif
    LOG_TELL("logger enabled");
}

bt_bool bt_logger_requests_quit() {
    return logger_requests_quit;
}

void bt_logger_shutdown() {
	#if defined(BT_WINDOWS) 
    VirtualFree(logs.ptr, 0, MEM_FREE | MEM_RELEASE);
    VirtualFree(logs.logs, 0, MEM_FREE | MEM_RELEASE);
	#else
    free(logs.ptr);
    free(logs.logs);
	#endif

	logger_requests_quit = bt_true;
}


