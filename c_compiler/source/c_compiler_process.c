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
#include <stdlib.h>

#define C_COMPILER_FILE_NAME_MAX_LENGTH 255

static const char* c_compiler_process_default_include_dirs[] = { 
    "./pc_includes", 
    "../pc_includes", 
    "/usr/include/peach-includes", 
    "/usr/include"
};

const char* c_compiler_include_dir_begin(c_compiler_process_t *process) {
    c_array_set_peek_pointer(process->include_dirs, 0);
    const char* dir = c_array_peek_ptr(process->include_dirs);
    return dir;
}

const char* c_compiler_include_dir_next(c_compiler_process_t *process) {
    const char* dir =c_array_peek_ptr(process->include_dirs);
    return dir;
}

void c_compiler_setup_default_include_directories(struct vector* include_vec) {
    s32 total = sizeof(c_compiler_process_default_include_dirs) / sizeof(const char*);
    for (s32 i = 0; i < total; ++i) {
        c_array_push(include_vec, &c_compiler_process_default_include_dirs[i]);
    }
}

c_compiler_process_t *c_compiler_process_create(const char *filename, const char *filename_out, s32 flags, c_compiler_process_t *parent_process) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        c_compiler_error(NULL, "invalid filename_out");
        return NULL;
    }

    FILE *out_file = NULL;
    if (filename_out) {
        out_file = fopen(filename_out, "w");
        if (!out_file) {
            return NULL;
        }
    }

    c_compiler_process_t *process = C_COMPILER_ALLOC(1, sizeof(c_compiler_process_t));
    process->tokens = c_array_create(sizeof(c_compiler_token_t));
    process->token_original = c_array_create(sizeof(c_compiler_token_t));
    process->nodes = c_array_create(sizeof(c_compiler_node_t*));
    process->node_tree = c_array_create(sizeof(c_compiler_node_t*));

    process->flags = flags;
    process->c_file.fp = file;
    process->o_file = out_file;
    process->generator = c_compiler_code_generator_new(process);
    process->resolver = c_compiler_resolver_default_new_process(process);

    c_compiler_symresolver_initialize(process);
    c_compiler_symresolver_new_table(process);

    if (parent_process) {
        process->preprocessor = parent_process->preprocessor;
        process->include_dirs = parent_process->include_dirs;
    } else {
        process->preprocessor = c_compiler_preprocessor_create(process);
        process->include_dirs = c_array_create(sizeof(const char*));
        // load the default include directories
        c_compiler_setup_default_include_directories(process->include_dirs);
    }

    char* path = malloc(C_COMPILER_FILE_NAME_MAX_LENGTH);
    memcpy(path, filename, strlen(filename));
    process->c_file.abs_path = path;
    c_compiler_node_set_array(process->nodes, process->node_tree);
    return process;
}

char c_compile_process_next_char(c_compiler_lexical_process_t *lex_process) {
    c_compiler_process_t *compiler = lex_process->compiler;
    compiler->pos.col += 1;
    char c = getc(compiler->c_file.fp);
    if (c == '\n') {
        compiler->pos.line +=1 ;
        compiler->pos.col = 1;
    }
    return c;
}

char c_compile_process_peek_char(c_compiler_lexical_process_t *lex_process) {
    c_compiler_process_t *compiler = lex_process->compiler;
    char c = getc(compiler->c_file.fp);
    ungetc(c, compiler->c_file.fp);
    return c;
}

void c_compile_process_push_char(c_compiler_lexical_process_t *lex_process, char c) {
    c_compiler_process_t *compiler = lex_process->compiler;
    ungetc(c, compiler->c_file.fp);
}