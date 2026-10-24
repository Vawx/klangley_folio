/* 
==============================================================================================================
written by kyle langley in 2026 as a portfolio piece. 

notible mentions:

this work is a culmination of a few different learning resources / instruction and therefore will resemble 
specific areas of other source material and folder structure.

Creating a C Compiler From Scratch: https://dragonzap.com/course/creating-a-c-compiler-from-scratch
Modern Compiler Implementation in C: https://www.amazon.com/dp/052158390X?psc=1&ref=ppx_pop_dt_b_product_details
Build Your Own Programming Language: A programmer's guide to designing compilers, interpreters, and DSLs for solving modern computing problems:
https://www.amazon.com/dp/1800204809?ref_=ppx_hzsearch_conn_dt_b_fed_asin_title_3

No "AI", "Agent" or other generative large-language models was used in any part of this code base
==============================================================================================================
*/

#include "c_compiler.h"
#include "c_array.h"
#include "c_assert.h"

#include <stdlib.h>

c_compiler_fixup_system_t *c_compiler_fixup_sys_new() {
	c_compiler_fixup_system_t *system = C_COMPILER_ALLOC(1, sizeof(c_compiler_fixup_system_t));
	system->fixups = c_array_create(sizeof(c_compiler_fixup_t));
	return system;
}

c_compiler_fixup_config_t *c_compiler_fixup_config(c_compiler_fixup_t *fixup) {
	return &fixup->config;
}

void c_compiler_fixup_free(c_compiler_fixup_t *fixup) {
	fixup->config.end(fixup);
	free(fixup);
}

void c_compiler_fixup_start_iteration(c_compiler_fixup_system_t *system) {
	c_array_set_peek_pointer(system->fixups, 0);
}

c_compiler_fixup_t *c_compiler_fixup_next(c_compiler_fixup_system_t *system) {
	return c_array_peek_ptr(system->fixups);
}

void c_compiler_fixup_sys_fixups_free(c_compiler_fixup_system_t *system) {
	c_compiler_fixup_start_iteration(system);
	c_compiler_fixup_t *fixup = c_compiler_fixup_next(system);
	while(fixup) {
		c_compiler_fixup_free(fixup);
		fixup = c_compiler_fixup_next(system);
	}
}

void c_compiler_fixup_sys_free(c_compiler_fixup_system_t *system) {
	c_compiler_fixup_sys_fixups_free(system);
	c_array_free(system->fixups);
	free(system);
}

int c_compiler_fixup_sys_unresolved_fixups_count(c_compiler_fixup_system_t *system) {
	s32 c = 0;
	c_compiler_fixup_start_iteration(system);
	c_compiler_fixup_t *fixup = c_compiler_fixup_next(system);
	while(fixup) {
		if(fixup->flags & C_COMPILER_FIXUP_FLAG_RESOLVED) {
			fixup = c_compiler_fixup_next(system);
			continue;
		}
		++c;
		fixup = c_compiler_fixup_next(system);
	}
	return c;
}

c_compiler_fixup_t *c_compiler_fixup_register(c_compiler_fixup_system_t *system, c_compiler_fixup_config_t *config) {
	c_compiler_fixup_t *fixup = C_COMPILER_ALLOC(1, sizeof(c_compiler_fixup_t));
	memcpy(&fixup->config, config, sizeof(c_compiler_fixup_config_t));
	fixup->system = system;
	c_array_push(system->fixups, fixup);
	return fixup;
}

boolean c_compiler_fixup_resolve(c_compiler_fixup_t *fixup) {
	if(c_compiler_fixup_config(fixup)->fix(fixup)) {
		fixup->flags |= C_COMPILER_FIXUP_FLAG_RESOLVED;
		return c_true;
	}
	return c_false;
}

void *c_compiler_fixup_private(c_compiler_fixup_t *fixup) {
	return c_compiler_fixup_config(fixup)->user_data;
}

boolean c_compiler_fixups_resolve(c_compiler_fixup_system_t *system) {
	c_compiler_fixup_start_iteration(system);
	c_compiler_fixup_t *fixup = c_compiler_fixup_next(system);
	while(fixup) {
		if(fixup->flags & C_COMPILER_FIXUP_FLAG_RESOLVED) {
			continue;
		}
		c_compiler_fixup_resolve(fixup);
		fixup = c_compiler_fixup_next(system);
	}
	return c_compiler_fixup_sys_unresolved_fixups_count(system) == 0;
}
