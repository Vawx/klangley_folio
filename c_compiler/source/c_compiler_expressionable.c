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

// internal
#include "c_compiler.h"
#include "c_array.h"
#include "c_assert.h"

// external
#include <stdlib.h>

/*
=========================================================
format: {operator1, operator2, operator3, NULL}
associations for expressionables
this is the operator precedence, or order in which nodes of these
types are processed.
=========================================================
*/
c_compiler_expressionable_op_precedence_group_t c_compiler_op_precedence[C_COMPILER_TOTAL_OPERATOR_GROUPS] = {
	{.operators = {"++", "--", "()", "[]", "(", "[", ".", "->", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"*", "/", "%", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"+", "-", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"<<", ">>", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"<", "<=", ">", ">=", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"==", "!=", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"&", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"^", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"|", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"&&", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"||", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT},
	{.operators = {"?", ":", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_RIGHT_TO_LEFT},
	{.operators = {"=", "+=", "-=", "*=", "/=", "%=", "<<=", ">>=", "&=", "^=", "|=", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_RIGHT_TO_LEFT},
	{.operators = {",", NULL}, .associtivity = C_COMPILER_ASSOCIATIVITY_LEFT_TO_RIGHT}};

void c_compiler_expressionable_ignore_nl(c_compiler_expressionable_t *expressionable, c_compiler_token_t *next_token);
void c_compiler_expressionable_parse(c_compiler_expressionable_t *expressionable);

void c_compiler_expressionable_error(c_compiler_expressionable_t *expressionable, const char *str) {
	c_assert(0 == 1 && str);
}

s32 c_compiler_expressionable_parse_single(c_compiler_expressionable_t *expressionable);

c_compiler_expressionable_callbacks_t *c_compiler_expressionable_callbacks(c_compiler_expressionable_t *expressionable) {
	return &expressionable->config.callbacks;
}

void *c_compiler_expressionable_node_pop(c_compiler_expressionable_t *expressionable) {
	void *last_node = c_array_back_ptr(expressionable->nodes);
	c_array_pop(expressionable->nodes);
	return last_node;
}

c_compiler_token_t *c_compiler_expressionable_token_next(c_compiler_expressionable_t *expressionable) {
	c_compiler_token_t *next_token = c_array_peek_no_increment(expressionable->tokens);
	c_compiler_expressionable_ignore_nl(expressionable, next_token);
	return c_array_peek(expressionable->tokens);
}

void c_compiler_expressionable_node_push(c_compiler_expressionable_t *expressionable, void *node_ptr) {
	c_array_push(expressionable->nodes, &node_ptr);
}

void *c_compiler_expressionable_node_peek_or_null(c_compiler_expressionable_t *expressionable) {
	return c_array_back_ptr_or_null(expressionable->nodes);
}

void c_compiler_expressionable_ignore_nl(c_compiler_expressionable_t *expressionable, c_compiler_token_t *next_token) {
	while(next_token && c_compiler_token_is_symbol(next_token, '\\')) {
		// skip '\'
		c_array_peek(expressionable->tokens);
		// skip new line token
		c_compiler_token_t *nl_token = c_array_peek(expressionable->tokens);
		c_assert(nl_token->type == C_COMPILER_TOKEN_TYPE_NEWLINE);
		next_token = c_array_peek_no_increment(expressionable->tokens);
	}
}

c_compiler_token_t *c_compiler_expressionable_peek_next(c_compiler_expressionable_t *expressionable) {
	c_compiler_token_t *next_token = c_array_peek_no_increment(expressionable->tokens);
	c_compiler_expressionable_ignore_nl(expressionable, next_token);
	return c_array_peek_no_increment(expressionable->tokens);
}

boolean c_compiler_expressionable_token_next_is_operator(c_compiler_expressionable_t *expressionable, const char *op) {
	c_compiler_token_t *token = c_compiler_expressionable_peek_next(expressionable);
	return c_compiler_token_is_operator(token, op);
}

void c_compiler_expressionable_init(c_compiler_expressionable_t *expressionable, c_array_t *token_vector, c_array_t *node_vector, c_compiler_expressionable_config_t *config, s32 flags) {
	memset(expressionable, 0, sizeof(c_compiler_expressionable_t));
	memcpy(&expressionable->config, config, sizeof(c_compiler_expressionable_config_t));

	expressionable->tokens = token_vector;
	expressionable->nodes = node_vector;
	expressionable->flags = flags;
}

c_compiler_expressionable_t *c_compiler_expressionable_create(c_compiler_expressionable_config_t *config, c_array_t *token_vector, c_array_t *node_vector, s32 flags) {
	c_assert(c_array_element_size(token_vector) == sizeof(c_compiler_token_t));
	c_compiler_expressionable_t *expressionable = C_COMPILER_ALLOC(1, sizeof(c_compiler_expressionable_t));
	c_compiler_expressionable_init(expressionable, token_vector, node_vector, config, flags);
	return expressionable;
}

s32 c_compiler_expressionable_parse_number(c_compiler_expressionable_t *expressionable) {
	void *node_ptr = c_compiler_expressionable_callbacks(expressionable)->handle_number_callback(expressionable);
	if(!node_ptr) {
		return -1;
	}
	c_compiler_expressionable_node_push(expressionable, node_ptr);
	return 0;
}

s32 c_compiler_expressionable_parse_identifier(c_compiler_expressionable_t *expressionable) {
	void *node_ptr = c_compiler_expressionable_callbacks(expressionable)->handle_identifier_callback(expressionable);
	if(!node_ptr) {
		return -1;
	}
	c_compiler_expressionable_node_push(expressionable, node_ptr);
	return 0;
}

s32 c_compiler_expressionable_parser_get_precedence_for_operator(const char *op, c_compiler_expressionable_op_precedence_group_t **group_out) {
	*group_out = NULL;
	for(s32 i = 0; i < C_COMPILER_TOTAL_OPERATOR_GROUPS; ++i) {
		for(s32 b = 0; c_compiler_op_precedence[i].operators[b]; ++b) {
			const char *_op = c_compiler_op_precedence[i].operators[b];
			if(C_COMPILER_STRING_EQUAL(op, _op)) {
				*group_out = &c_compiler_op_precedence[i];
				return i;
			}
		}
	}
	return -1;
}

boolean c_compiler_expressionable_parser_left_op_has_priority(const char *op_left, const char *op_right) {
	c_compiler_expressionable_op_precedence_group_t *group_left = NULL;
	c_compiler_expressionable_op_precedence_group_t *group_right = NULL;

	if(C_COMPILER_STRING_EQUAL(op_left, op_right)) {
		return c_false;
	}

	s32 precedence_left = c_compiler_expressionable_parser_get_precedence_for_operator(op_left, &group_left);
	s32 precedence_right = c_compiler_expressionable_parser_get_precedence_for_operator(op_right, &group_right);
	if(group_left->associtivity == C_COMPILER_ASSOCIATIVITY_RIGHT_TO_LEFT) {
		return c_false;
	}
	return precedence_left <= precedence_right;
}

void c_compiler_expressionable_parser_node_shift_children_left(c_compiler_expressionable_t *expressionable, void *node) {
	s32 node_type = c_compiler_expressionable_callbacks(expressionable)->get_node_type(expressionable, node);
	c_assert(node_type == C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION);

	void *left_node = c_compiler_expressionable_callbacks(expressionable)->get_left_node(expressionable, node);
	void *right_node = c_compiler_expressionable_callbacks(expressionable)->get_right_node(expressionable, node);
	s32 right_node_type = c_compiler_expressionable_callbacks(expressionable)->get_node_type(expressionable, right_node);
	c_assert(right_node_type == C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION);

	const char *right_op = c_compiler_expressionable_callbacks(expressionable)->get_node_operator(expressionable, right_node);
	void *new_exp_left_node = left_node;
	void *new_exp_right_node = c_compiler_expressionable_callbacks(expressionable)->get_left_node(expressionable, right_node);
	const char *node_op = c_compiler_expressionable_callbacks(expressionable)->get_node_operator(expressionable, node);
	c_compiler_expressionable_callbacks(expressionable)->make_expression_node(expressionable, new_exp_left_node, new_exp_right_node, node_op);

	void *new_left_operand = c_compiler_expressionable_node_pop(expressionable);
	void *new_right_operand = c_compiler_expressionable_callbacks(expressionable)->get_right_node(expressionable, right_node);
	c_compiler_expressionable_callbacks(expressionable)->set_exp_node(expressionable, node, new_left_operand, new_right_operand, right_op);
}

void c_compiler_expressionable_parser_reorder_expression(c_compiler_expressionable_t *expressionable, void **node_out) {
	void *node = *node_out;
	s32 node_type = c_compiler_expressionable_callbacks(expressionable)->get_node_type(expressionable, node);
	if(node_type != C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION) {
		return;
	}
	void *left_node = c_compiler_expressionable_callbacks(expressionable)->get_left_node(expressionable, node);
	void *right_node = c_compiler_expressionable_callbacks(expressionable)->get_right_node(expressionable, node);

	s32 left_node_type = c_compiler_expressionable_callbacks(expressionable)->get_node_type(expressionable, left_node);
	s32 right_node_type = c_compiler_expressionable_callbacks(expressionable)->get_node_type(expressionable, right_node);
	c_assert(left_node_type >= 0);
	c_assert(right_node_type >= 0);

	if(left_node_type != C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION && right_node && right_node_type != C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION) {
		return;
	}

	if(left_node_type != C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION && right_node && right_node_type == C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION) {
		const char *right_op = c_compiler_expressionable_callbacks(expressionable)->get_node_operator(expressionable, right_node);
		const char *main_op = c_compiler_expressionable_callbacks(expressionable)->get_node_operator(expressionable, node);

		if(c_compiler_expressionable_parser_left_op_has_priority(main_op, right_op)) {
			c_compiler_expressionable_parser_node_shift_children_left(expressionable, node);

			void **address_of_left = c_compiler_expressionable_callbacks(expressionable)->get_left_node_address(expressionable, node);
			void **address_of_right = c_compiler_expressionable_callbacks(expressionable)->get_right_node_address(expressionable, node);
			c_compiler_expressionable_parser_reorder_expression(expressionable, address_of_left);
			c_compiler_expressionable_parser_reorder_expression(expressionable, address_of_right);
		}
	}
}

boolean c_compiler_expressionable_generic_type_is_value_expressionable(s32 type) {
	return  type == C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_NUMBER ||
		type == C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_IDENTIFIER ||
		type == C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_UNARY ||
		type == C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_PARENTHESES ||
		type == C_COMPILER_EXPRESSIONABLE_GENERIC_TYPE_EXPRESSION;
}

void c_compiler_expressionable_expect_op(c_compiler_expressionable_t *expressionable, const char *op) {
	c_compiler_token_t *next_token = c_compiler_expressionable_token_next(expressionable);
	if(next_token == NULL || !c_compiler_token_is_operator(next_token, op)) {
		c_compiler_expressionable_error(expressionable, "expecting operator but something else was provided\n");
	}
}

void c_compiler_expressionable_expect_sym(c_compiler_expressionable_t *expressionable, char c) {
	c_compiler_token_t *next_token = c_compiler_expressionable_token_next(expressionable);
	if(next_token && !c_compiler_token_is_symbol(next_token, c)) {
		c_compiler_expressionable_error(expressionable, "expecting different symbol than what was provided");
	}
}

void c_compiler_expressionable_deal_with_additional_expression(c_compiler_expressionable_t *expressionable) {
	if(c_compiler_is_operator_token(c_compiler_expressionable_peek_next(expressionable))) {
		c_compiler_expressionable_parse(expressionable);
	}
}

void c_compiler_expressionable_parse_parentheses(c_compiler_expressionable_t *expressionable) {
	void *left_node = NULL;
	void *tmp_node = c_compiler_expressionable_node_peek_or_null(expressionable);
	s32 tmp_type = tmp_node ? c_compiler_expressionable_callbacks(expressionable)->get_node_type(expressionable, tmp_node) : -1;
	if(tmp_node && c_compiler_expressionable_generic_type_is_value_expressionable(tmp_type)) {
		left_node = tmp_node;
		c_compiler_expressionable_node_pop(expressionable);
	}
	c_compiler_expressionable_expect_op(expressionable, "(");
	c_compiler_expressionable_parse(expressionable);
	c_compiler_expressionable_expect_sym(expressionable, ')');
	void *exp_node = c_compiler_expressionable_node_pop(expressionable);
	c_compiler_expressionable_callbacks(expressionable)->make_parentheses_node(expressionable, exp_node);
	if(left_node) {
		void *parentheses_node = c_compiler_expressionable_node_pop(expressionable);
		c_compiler_expressionable_callbacks(expressionable)->make_expression_node(expressionable, left_node, parentheses_node, "()");
	}
	c_compiler_expressionable_deal_with_additional_expression(expressionable);
}

s32 c_compiler_expressionable_get_pointer_depth(c_compiler_expressionable_t *expressionable) {
	s32 depth = 0;
	while(c_compiler_expressionable_token_next_is_operator(expressionable, "*")) {
		depth += 1;
		c_compiler_expressionable_token_next(expressionable);
	}
	return depth;
}

void c_compiler_expressionable_parse_for_indirection_unary(c_compiler_expressionable_t *expressionable) {
	s32 depth = c_compiler_expressionable_get_pointer_depth(expressionable);

	c_compiler_expressionable_parse(expressionable);

	void *unary_operand_node = c_compiler_expressionable_node_pop(expressionable);
	c_compiler_expressionable_callbacks(expressionable)->make_unary_indirection_node(expressionable, depth, unary_operand_node);
}

void c_compiler_expressionable_parse_for_normal_unary(c_compiler_expressionable_t *expressionable) {
	c_compiler_expressionable_parse(expressionable);

	const char *unary_op = c_compiler_expressionable_token_next(expressionable)->s_val;
	void *unary_operand_node = c_compiler_expressionable_node_pop(expressionable);
	c_compiler_expressionable_callbacks(expressionable)->make_unary_node(expressionable, unary_op, unary_operand_node);
}

void c_compiler_expressionable_parse_unary(c_compiler_expressionable_t *expressionable) {
	const char *unary_op = c_compiler_expressionable_peek_next(expressionable)->s_val;
	if(c_compiler_op_is_indirection(unary_op)) {
		c_compiler_expressionable_parse_for_indirection_unary(expressionable);
		return;
	}
	c_compiler_expressionable_parse_for_normal_unary(expressionable);
	c_compiler_expressionable_deal_with_additional_expression(expressionable);
}

void c_compiler_expressionable_parse_for_operator(c_compiler_expressionable_t *expressionable) {
	c_compiler_token_t *op_token = c_compiler_expressionable_peek_next(expressionable);
	const char *op = op_token->s_val;
	void *node_left = c_compiler_expressionable_node_peek_or_null(expressionable);
	if(!node_left) {
		if(!c_compiler_is_unary_operator(op)) {
			c_compiler_expressionable_error(expressionable, "Not a unary operator..");
		}
		c_compiler_expressionable_parse_unary(expressionable);
		return;
	}

	// pop the operator token
	c_compiler_expressionable_token_next(expressionable);

	// pop the left node
	c_compiler_expressionable_node_pop(expressionable);

	if(c_compiler_expressionable_peek_next(expressionable)->type == C_COMPILER_TOKEN_TYPE_OPERATOR) {
		if(C_COMPILER_STRING_EQUAL(c_compiler_expressionable_peek_next(expressionable)->s_val, "(")) {
			c_compiler_expressionable_parse_parentheses(expressionable);
		} else if(c_compiler_is_unary_operator(c_compiler_expressionable_peek_next(expressionable)->s_val)) {
			c_compiler_expressionable_parse_unary(expressionable);
		} else {
			c_compiler_expressionable_error(expressionable, "Two operators are not expected for the given expression");
		}
	} else {
		// parse the right operand
		c_compiler_expressionable_parse(expressionable);
	}

	void *node_right = c_compiler_expressionable_node_pop(expressionable);
	c_compiler_expressionable_callbacks(expressionable)->make_expression_node(expressionable, node_left, node_right, op);

	void *exp_node = c_compiler_expressionable_node_pop(expressionable);
	c_compiler_expressionable_parser_reorder_expression(expressionable, &exp_node);
	c_compiler_expressionable_node_push(expressionable, exp_node);
}

void c_compiler_expressionable_parse_tenary(c_compiler_expressionable_t *expressionable) {
	void *condition_operand = c_compiler_expressionable_node_pop(expressionable);
	c_compiler_expressionable_expect_op(expressionable, "?");

	// parse the TRUE part of the tenary
	c_compiler_expressionable_parse(expressionable);
	void *true_result_node = c_compiler_expressionable_node_pop(expressionable);
	c_compiler_expressionable_expect_sym(expressionable, ':');

	// parse the FALSE result
	c_compiler_expressionable_parse(expressionable);
	void *false_result_node = c_compiler_expressionable_node_pop(expressionable);

	c_compiler_expressionable_callbacks(expressionable)->make_tenary_node(expressionable, true_result_node, false_result_node);

	void *tenary_node = c_compiler_expressionable_node_pop(expressionable);
	c_compiler_expressionable_callbacks(expressionable)->make_expression_node(expressionable, condition_operand, tenary_node, "?");
}

s16 c_compiler_expressionable_parse_exp(c_compiler_expressionable_t *expressionable, c_compiler_token_t *token) {
	if(C_COMPILER_STRING_EQUAL(c_compiler_expressionable_peek_next(expressionable)->s_val, "(")) {
		c_compiler_expressionable_parse_parentheses(expressionable);
	} else if(C_COMPILER_STRING_EQUAL(c_compiler_expressionable_peek_next(expressionable)->s_val, "?")) {
		c_compiler_expressionable_parse_tenary(expressionable);
	} else {
		c_compiler_expressionable_parse_for_operator(expressionable);
	}
	return 0;
}

s32 c_compiler_expressionable_parse_token(c_compiler_expressionable_t *expressionable, c_compiler_token_t *token, s32 flags) {
	s32 res = -1;
	switch(token->type) {
		case C_COMPILER_TOKEN_TYPE_NUMBER: {
			c_compiler_expressionable_parse_number(expressionable);
			res = 0;
		} break;
		case C_COMPILER_TOKEN_TYPE_IDENTIFIER: {
			c_compiler_expressionable_parse_identifier(expressionable);
			res = 0;
		} break;
		case C_COMPILER_TOKEN_TYPE_OPERATOR: {
			c_compiler_expressionable_parse_exp(expressionable, token);
		}break;
	}
	return res;
}

s32 c_compiler_expressionable_parse_single_with_flags(c_compiler_expressionable_t *expressionable, s32 flags) {
	s32 res = -1;
	c_compiler_token_t *token = c_compiler_expressionable_peek_next(expressionable);
	if(!token) {
		return -1;
	}

	if(c_compiler_expressionable_callbacks(expressionable)->is_custom_operator(expressionable, token)) {
		token->flags |= C_COMPILER_TOKEN_FLAG_IS_CUSTOM_OPERATOR;
		c_compiler_expressionable_parse_exp(expressionable, token);
	} else {
		res = c_compiler_expressionable_parse_token(expressionable, token, flags);
	}

	void *node = c_compiler_expressionable_node_pop(expressionable);
	if(c_compiler_expressionable_callbacks(expressionable)->expecting_additional_node(expressionable, node)) {
		c_compiler_expressionable_parse_single(expressionable);
		void *additional_node = c_compiler_expressionable_node_peek_or_null(expressionable);
		if(c_compiler_expressionable_callbacks(expressionable)->should_join_nodes(expressionable, node, additional_node)) {
			void *new_node = c_compiler_expressionable_callbacks(expressionable)->join_nodes(expressionable, node, additional_node);
			c_compiler_expressionable_node_pop(expressionable);
			node = new_node;
		}
	}
	c_compiler_expressionable_node_push(expressionable, node);
	return res;
}

s32 c_compiler_expressionable_parse_single(c_compiler_expressionable_t *expressionable) {
	return c_compiler_expressionable_parse_single_with_flags(expressionable, 0);
}

void c_compiler_expressionable_parse(c_compiler_expressionable_t *expressionable) {
	while(c_compiler_expressionable_parse_single(expressionable) == 0) {}
}