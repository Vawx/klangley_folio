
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

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// test file used for developing this c compiler. this isnt a proper example or unit test. it is a file to verify changes
// and updates during the creation of the compiler.
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int test = 4;
float testf = 3.1415f;

void test_function_no_arg() {

}

void test_function_arg(int x, int y) {

}

int test_func_return_no_arg() {
	return 4;
}

int test_func_return_arg(int a, int b) {
	return a * b;
}

