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

#include "c_compiler_parser.h"

#include <stdlib.h>

static c_compiler_process_t *current_process = NULL;
static c_compiler_fixup_system_t *parser_fixup_sys = NULL;
static c_compiler_token_t *parser_last_token = NULL;

extern c_compiler_node_t *parser_current_body;
extern c_compiler_node_t *parser_current_function;

// C_COMPILER_NODE_TYPE_BLANK
c_compiler_node_t *parser_blank_node = NULL;

extern c_compiler_expressionable_op_precedence_group_t c_compiler_op_precedence[C_COMPILER_TOTAL_OPERATOR_GROUPS];
void c_compiler_parser_end_switch_statement(c_compiler_parser_history_switch_t *switch_history) { /* nothing */ }
void c_compiler_parse_for_cast();
void c_compiler_parser_datatype_init_type_and_size_for_primitive(c_compiler_token_t *datatype_token, c_compiler_token_t *datatype_secondary_token, c_compiler_data_type_t *datatype_out);

c_compiler_parser_scope_entity_t *c_compiler_parser_new_scope_entity(c_compiler_node_t *node, s32 stack_offset, s32 flags) {
	c_compiler_parser_scope_entity_t *entity = C_COMPILER_ALLOC(1, sizeof(c_compiler_parser_scope_entity_t));
	entity->node = node;
	entity->flags = flags;
	entity->stack_offset = stack_offset;
	return entity;
}

c_compiler_parser_scope_entity_t *c_compiler_parser_scope_last_entity_stop_global_scope() {
	return c_compiler_scope_last_entity_stop_at(current_process, current_process->scope.root);
}

c_compiler_parser_history_t *c_compiler_parser_history_begin(s32 flags) {
	c_compiler_parser_history_t *history = C_COMPILER_ALLOC(1, sizeof(c_compiler_parser_history_t));
	history->flags = flags;
	return history;
}

c_compiler_parser_history_t *c_compiler_parser_history_down(c_compiler_parser_history_t *history, s32 flags) {
	c_compiler_parser_history_t *new_history = C_COMPILER_ALLOC(1, sizeof(c_compiler_parser_history_t));
	memcpy(new_history, history, sizeof(c_compiler_parser_history_t));
	new_history->flags = flags;
	return new_history;
}

c_compiler_parser_history_switch_t c_compiler_parser_new_switch_statement(c_compiler_parser_history_t *history) {
	memset(&history->switch_stmt, 0, sizeof(&history->switch_stmt));
	history->switch_stmt.case_data = C_COMPILER_ALLOC(1, sizeof(c_compiler_parser_history_cases_t));
	history->switch_stmt.case_data->cases = c_array_create(sizeof(c_compiler_parser_history_switch_t));
	history->flags |= C_COMPILER_PARSER_HISTORY_FLAG_IN_SWITCH_STATEMENT;
	return history->switch_stmt;
}

void c_compiler_parser_register_case(c_compiler_parser_history_t *history, c_compiler_node_t *case_node) {
	c_assert(history->flags & C_COMPILER_PARSER_HISTORY_FLAG_IN_SWITCH_STATEMENT);
	c_compiler_parsed_switch_case_t scase = {0};
	scase.index = case_node->stmt.case_stmt.exp->ll_num;
	c_array_push(history->switch_stmt.case_data->cases, &scase);
}


void c_compiler_parser_scope_new() {
	c_compiler_scope_new(current_process, 0);
}

void c_compiler_parser_scope_finish() {
	c_compiler_scope_finish(current_process);
}

c_compiler_parser_scope_entity_t *c_compiler_parser_scope_last_entity() {
	return c_compiler_scope_last_entity(current_process);
}

void c_compiler_parser_scope_push(c_compiler_parser_scope_entity_t *entity, s32 size) {
	c_compiler_scope_push(current_process, entity, size);
}

static void c_compiler_parser_ignore_nl_or_comment(c_compiler_token_t *token) {
	while(token && c_compiler_token_is_nl_or_comment_or_newline_seperator(token)) {
		// skip next 
		c_array_peek(current_process->tokens);
		token = c_array_peek_no_increment(current_process->tokens);
	}
}

static c_compiler_token_t *c_compiler_parser_token_next() {
	c_compiler_token_t *next_token = c_array_peek_no_increment(current_process->tokens);
	c_compiler_parser_ignore_nl_or_comment(next_token);
	if(next_token) {
		current_process->pos = next_token->pos;
	}
	parser_last_token = next_token;
	return c_array_peek(current_process->tokens);
}

static c_compiler_token_t *c_compiler_parser_token_peek_next() {
	c_compiler_token_t *next_token = c_array_peek_no_increment(current_process->tokens);
	c_compiler_parser_ignore_nl_or_comment(next_token);
	return c_array_peek_no_increment(current_process->tokens);
}

static boolean c_compiler_parser_token_next_is_operator(const char *op) {
	c_compiler_token_t *token = c_compiler_parser_token_peek_next();
	return c_compiler_token_is_operator(token, op);
}

static boolean c_compiler_parser_token_next_is_keyword(const char *keyword) {
	c_compiler_token_t *token = c_compiler_parser_token_peek_next();
	return c_compiler_token_is_keyword(token, keyword);
}

static boolean c_compiler_parser_token_next_is_symbol(char c) {
	c_compiler_token_t *token = c_compiler_parser_token_peek_next();
	return c_compiler_token_is_symbol(token, c);
}

static void c_compiler_parser_expect_sym(char c) {
	c_compiler_token_t *next_token = c_compiler_parser_token_next();
	if(!next_token || next_token->type != C_COMPILER_TOKEN_TYPE_SYMBOL || next_token->c_val != c) {
		c_compiler_error(current_process, "expected symbol %c\n", c);
	}
}

static void c_compiler_parser_expect_op(const char *op) {
	c_compiler_token_t *next_token = c_compiler_parser_token_next();
	if(!next_token || next_token->type != C_COMPILER_TOKEN_TYPE_OPERATOR || !C_COMPILER_STRING_EQUAL(next_token->s_val, op)) {
		c_compiler_error(current_process, "expected operator %s\n", next_token->s_val);
	}
}

static void c_compiler_parser_expect_keyword(const char *keyword) {
	c_compiler_token_t *next_token = c_compiler_parser_token_next();
	if(!next_token || next_token->type != C_COMPILER_TOKEN_TYPE_KEYWORD || !C_COMPILER_STRING_EQUAL(next_token->s_val, keyword)) {
		c_compiler_error(current_process, "Expecting the keyword %s but something was provided\n", keyword);
	}
}

void c_compiler_parser_single_token_to_node() {
	c_compiler_token_t *token = c_compiler_parser_token_next();
	c_compiler_node_t *node = NULL;
	switch(token->type) {
		case C_COMPILER_TOKEN_TYPE_NUMBER: {
			node = c_compiler_node_create(&(c_compiler_node_t) { .type = C_COMPILER_NODE_TYPE_NUMBER, .ll_num = token->ll_num });
		}break;
		case C_COMPILER_TOKEN_TYPE_IDENTIFIER: {
			node = c_compiler_node_create(&(c_compiler_node_t) { .type = C_COMPILER_NODE_TYPE_IDENTIFIER, .s_val = token->s_val });
		}break;
		case C_COMPILER_TOKEN_TYPE_STRING: {
			node = c_compiler_node_create(&(c_compiler_node_t) { .type = C_COMPILER_NODE_TYPE_STRING, .s_val = token->s_val });
		}break;
		default: {
			c_compiler_error(current_process, "not a token that can be converted to node");
		}
	}
}

void c_compiler_parser_expressionable_for_op(c_compiler_parser_history_t *history, const char *op) {
	c_compiler_parser_expressionable(history);
}

static s32 c_compiler_parser_get_precedence_for_operator(const char *op, c_compiler_expressionable_op_precedence_group_t **group_out) {
	*group_out = NULL;
	for(s32 i = 0; i < C_COMPILER_TOTAL_OPERATOR_GROUPS; ++i) {
		for(s32 j = 0; c_compiler_op_precedence[i].operators[j]; ++j) {
			const char *_op = c_compiler_op_precedence[i].operators[j];
			if(C_COMPILER_STRING_EQUAL(op, _op)) {
				*group_out = &c_compiler_op_precedence[i];
				return i;
			}
		}
	}
	return -1;
}

static boolean c_compiler_parser_left_op_has_priority(const char *op_left, const char *op_right) {
	c_compiler_expressionable_op_precedence_group_t *group_left = NULL;
	c_compiler_expressionable_op_precedence_group_t *group_right = NULL;
	if(C_COMPILER_STRING_EQUAL(op_left, op_right)) {
		return c_false;
	}

	s32 precdence_left = c_compiler_parser_get_precedence_for_operator(op_left, &group_left);
	s32 precdence_right = c_compiler_parser_get_precedence_for_operator(op_right, &group_right);
	if(group_left->associtivity == C_COMPILER_ASSOCIATIVITY_RIGHT_TO_LEFT) {
		return c_false;
	}

	return precdence_left <= precdence_right;
}

void c_compiler_parser_node_shift_children_left(c_compiler_node_t *node) {
	c_assert(node->type == C_COMPILER_NODE_TYPE_EXPRESSION);
	c_assert(node->exp.right->type == C_COMPILER_NODE_TYPE_EXPRESSION);

	const char *right_op = node->exp.right->exp.op;
	c_compiler_node_t *new_exp_left_node = node->exp.left;
	c_compiler_node_t *new_exp_right_node = node->exp.right->exp.left;
	c_compiler_make_exp_node(new_exp_left_node, new_exp_right_node, node->exp.op);

	// (50*20)
	c_compiler_node_t *new_left_operand = c_compiler_node_pop();
	// 120
	c_compiler_node_t *new_right_operand = node->exp.right->exp.right;
	node->exp.left = new_left_operand;
	node->exp.right = new_right_operand;
	node->exp.op = right_op;
}

void c_compiler_parser_node_move_right_left_to_left(c_compiler_node_t *node) {
	c_compiler_make_exp_node(node->exp.left, node->exp.right->exp.left, node->exp.op);
	c_compiler_node_t *completed_node = c_compiler_node_pop();

	// deal with the right node
	const char *new_op = node->exp.right->exp.op;
	node->exp.left = completed_node;
	node->exp.right = node->exp.right->exp.right;
	node->exp.op = new_op;
}

void c_compiler_parser_reorder_expression(c_compiler_node_t **node_out) {
	c_compiler_node_t *node = *node_out;
	if(node->type != C_COMPILER_NODE_TYPE_EXPRESSION) {
		return;
	}

	// no expressions
	if(node->exp.left->type != C_COMPILER_NODE_TYPE_EXPRESSION && node->exp.right && node->exp.right->type != C_COMPILER_NODE_TYPE_EXPRESSION) {
		return;
	}


	// reordering (operator precendence) example order:
	// 1) 50*(30+20)
	// 2) 50*EXPRESSION (30+20)
	// 3) EXPRESSION(50*EXPRESSION(30+20)
	// 4) 50*(30+20)
	if(node->exp.left->type != C_COMPILER_NODE_TYPE_EXPRESSION && node->exp.right && node->exp.right->type == C_COMPILER_NODE_TYPE_EXPRESSION) {
		const char *right_op = node->exp.right->exp.op;
		if(c_compiler_parser_left_op_has_priority(node->exp.op, right_op)) {
			// 50*E(20+120)
			// E(50*20)+120
			c_compiler_parser_node_shift_children_left(node);
			c_compiler_parser_reorder_expression(&node->exp.left);
			c_compiler_parser_reorder_expression(&node->exp.right);
		}
	}

	if((c_compiler_is_array_node(node->exp.left) && c_compiler_is_node_assignment(node->exp.right)) || ((c_compiler_node_is_expression(node->exp.left, "()") || c_compiler_node_is_expression(node->exp.left, "[]")) && c_compiler_node_is_expression(node->exp.right, ","))) {
		c_compiler_parser_node_move_right_left_to_left(node);
	}
}

boolean c_compiler_parser_is_unary_operator(const char *op) {
	return c_compiler_is_unary_operator(op);
}

void c_compiler_parser_for_indirection_unary() {
	s32 depth = c_compiler_parser_get_pointer_depth();
	c_compiler_parser_expressionable(c_compiler_parser_history_begin(C_COMPILER_EXPRESSION_IS_UNARY));
	c_compiler_node_t *unary_operand_node = c_compiler_node_pop();
	c_compiler_make_unary_node("*", unary_operand_node, 0);

	c_compiler_node_t *unary_node = c_compiler_node_pop();
	unary_node->unary.indirection.depth = depth;
	c_compiler_node_push(unary_node);
}

void c_compiler_parser_for_normal_unary() {
	const char *unary_op = c_compiler_parser_token_next()->s_val;
	c_compiler_parser_expressionable(c_compiler_parser_history_begin(C_COMPILER_EXPRESSION_IS_UNARY));
	c_compiler_node_t *unary_operand_node = c_compiler_node_pop();
	c_compiler_make_unary_node(unary_op, unary_operand_node, 0);
}

void c_compiler_parser_for_unary() {
	const char *unary_op = c_compiler_parser_token_peek_next()->s_val;
	if(c_compiler_op_is_indirection(unary_op)) {
		c_compiler_parser_for_indirection_unary();
		return;
	}

	c_compiler_parser_for_normal_unary();
	c_compiler_parser_deal_with_additional_expression();
}

void c_compiler_parser_for_left_operanded_unary(c_compiler_node_t *left_operand_node, const char *unary_op) {
	c_compiler_make_unary_node(unary_op, left_operand_node, C_COMPILER_UNARY_FLAG_IS_LEFT_OPERANDED_UNARY);
}

void c_compiler_parser_for_parentheses(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_op("(");
	if(c_compiler_parser_token_peek_next()->type == C_COMPILER_TOKEN_TYPE_KEYWORD) {
		c_compiler_parse_for_cast();
		return;
	}

	c_compiler_node_t *left_node = NULL;
	c_compiler_node_t *tmp_node = c_compiler_node_peek_or_null();

	// test(50+20)
	if(tmp_node && c_compiler_node_is_value_type(tmp_node)) {
		left_node = tmp_node;
		c_compiler_node_pop();
	}

	c_compiler_node_t *exp_node = parser_blank_node;
	if(!c_compiler_parser_token_next_is_symbol(')')) {
		c_compiler_parser_expressionable_root(c_compiler_parser_history_begin(0));
		exp_node = c_compiler_node_pop();
	}
	c_compiler_parser_expect_sym(')');
	c_compiler_make_exp_parentheses_node(exp_node);

	if(left_node) {
		c_compiler_node_t *parentheses_node = c_compiler_node_pop();
		c_compiler_make_exp_node(left_node, parentheses_node, "()");
	}

	c_compiler_parser_deal_with_additional_expression();
}

void c_compiler_parser_exp_normal(c_compiler_parser_history_t *history) {
	c_compiler_token_t *op_token = c_compiler_parser_token_peek_next();
	const char *op = op_token->s_val;
	c_compiler_node_t *node_left = c_compiler_node_peek_expressionable_or_null();
	if(!node_left) {
		if(!c_compiler_parser_is_unary_operator(op)) {
			c_compiler_error(current_process, "The given expression has no left operand");
		}
		c_compiler_parser_for_unary();
		return;
	}

	// pop operator token
	c_compiler_parser_token_next();

	// pop left node
	c_compiler_node_pop();

	if(c_compiler_is_left_operanded_unary_operator(op)) {
		c_compiler_parser_for_left_operanded_unary(node_left, op);
		return;
	}

	node_left->flags |= C_COMPILER_NODE_FLAG_INSIDE_EXPRESSION;

	if(c_compiler_parser_token_peek_next()->type == C_COMPILER_TOKEN_TYPE_OPERATOR) {
		if(C_COMPILER_STRING_EQUAL(c_compiler_parser_token_peek_next()->s_val, "(")) {
			c_compiler_parser_for_parentheses(c_compiler_parser_history_down(history, history->flags | C_COMPILER_PARSER_HISTORY_FLAG_PARENTHESES_IS_NOT_A_FUNCTION_CALL));
		} else if(c_compiler_parser_is_unary_operator(c_compiler_parser_token_peek_next()->s_val)) {
			c_compiler_parser_for_unary();
		} else {
			c_compiler_error(current_process, "Two operators are expected for a given expression for operator %s\n", c_compiler_parser_token_peek_next()->s_val);
		}
	} else {
		c_compiler_parser_expressionable_for_op(c_compiler_parser_history_down(history, history->flags), op);
	}

	c_compiler_node_t *node_right = c_compiler_node_pop();
	node_right->flags |= C_COMPILER_NODE_FLAG_INSIDE_EXPRESSION;

	c_compiler_make_exp_node(node_left, node_right, op);
	c_compiler_node_t *exp_node = c_compiler_node_pop();

	// reorder expression
	c_compiler_parser_reorder_expression(&exp_node);
	c_compiler_node_push(exp_node);
}

void c_compiler_parse_for_cast() {
	// "(" is already parsed i.e (char) seen as char)
	c_compiler_data_type_t data_type = {0};
	c_compiler_parser_data_type(&data_type);
	c_compiler_parser_expect_sym(')');

	c_compiler_parser_expressionable(c_compiler_parser_history_begin(0));
	c_compiler_node_t *operand_node = c_compiler_node_pop();
	c_compiler_make_cast_node(&data_type, operand_node);
}

void c_compiler_parser_deal_with_additional_expression() {
	if(c_compiler_parser_token_peek_next()->type == C_COMPILER_TOKEN_TYPE_OPERATOR) {
		c_compiler_parser_expressionable(c_compiler_parser_history_begin(0));
	}
}

void c_compiler_parser_for_comma(c_compiler_parser_history_t *history) {
	// skip comma
	c_compiler_parser_token_next();
	c_compiler_node_t *left_node = c_compiler_node_pop();
	c_compiler_parser_expressionable_root(history);
	c_compiler_node_t *right_node = c_compiler_node_pop();
	c_compiler_make_exp_node(left_node, right_node, ",");
}

void c_compiler_parser_for_array(c_compiler_parser_history_t *history) {
	c_compiler_node_t *left_node = c_compiler_node_peek_or_null();
	if(left_node) {
		c_compiler_node_pop();
	}

	c_compiler_parser_expect_op("[");
	c_compiler_parser_expressionable_root(history);
	c_compiler_parser_expect_sym(']');

	c_compiler_node_t *exp_node = c_compiler_node_pop();
	c_compiler_make_bracket_node(exp_node);

	if(left_node) {
		c_compiler_node_t *bracket_node = c_compiler_node_pop();
		c_compiler_make_exp_node(left_node, bracket_node, "[]");
	}
}

s32 c_compiler_parser_exp(c_compiler_parser_history_t *history) {
	if(history->flags & C_COMPILER_EXPRESSION_IS_UNARY && !c_compiler_unary_operand_compatible(c_compiler_parser_token_peek_next())) {
		return -1;
	}

	if(C_COMPILER_STRING_EQUAL(c_compiler_parser_token_peek_next()->s_val, "(")) {
		c_compiler_parser_for_parentheses(history);
	} else if(C_COMPILER_STRING_EQUAL(c_compiler_parser_token_peek_next()->s_val, "[")) {
		c_compiler_parser_for_array(history);
	} else if(C_COMPILER_STRING_EQUAL(c_compiler_parser_token_peek_next()->s_val, "?")) {
		c_compiler_parser_for_tenary(history);
	} else if(C_COMPILER_STRING_EQUAL(c_compiler_parser_token_peek_next()->s_val, ",")) {
		c_compiler_parser_for_comma(history);
	} else {
		c_compiler_parser_exp_normal(history);
	}
	return 0;
}

void c_compiler_parser_identifier(c_compiler_parser_history_t *history) {
	c_assert(c_compiler_parser_token_peek_next()->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER);
	c_compiler_parser_single_token_to_node();
}

static boolean c_compiler_parser_is_keyword_variable_modifier(const char *val) {
	return C_COMPILER_STRING_EQUAL(val, "unsigned") ||
		C_COMPILER_STRING_EQUAL(val, "signed") ||
		C_COMPILER_STRING_EQUAL(val, "static") ||
		C_COMPILER_STRING_EQUAL(val, "const") ||
		C_COMPILER_STRING_EQUAL(val, "extern") ||
		C_COMPILER_STRING_EQUAL(val, "__ignore_typecheck__");
}

void c_compiler_parser_datatype_modifiers(c_compiler_data_type_t *data_type) {
	c_compiler_token_t *token = c_compiler_parser_token_peek_next();
	while(token && token->type == C_COMPILER_TOKEN_TYPE_KEYWORD) {
		if(!c_compiler_parser_is_keyword_variable_modifier(token->s_val)) {
			break;
		}

		if(C_COMPILER_STRING_EQUAL(token->s_val, "signed")) {
			data_type->flags |= C_COMPILER_DATATYPE_FLAG_IS_SIGNED;
		} else if(C_COMPILER_STRING_EQUAL(token->s_val, "unsigned")) {
			data_type->flags &= ~C_COMPILER_DATATYPE_FLAG_IS_SIGNED;
		} else if(C_COMPILER_STRING_EQUAL(token->s_val, "static")) {
			data_type->flags |= C_COMPILER_DATATYPE_FLAG_IS_STATIC;
		} else if(C_COMPILER_STRING_EQUAL(token->s_val, "const")) {
			data_type->flags |= C_COMPILER_DATATYPE_FLAG_IS_CONST;
		} else if(C_COMPILER_STRING_EQUAL(token->s_val, "extern")) {
			data_type->flags |= C_COMPILER_DATATYPE_FLAG_IS_EXTERN;
		} else if(C_COMPILER_STRING_EQUAL(token->s_val, "__ignore_typecheck__")) {
			data_type->flags |= C_COMPILER_DATATYPE_FLAG_IGNORE_TYPE_CHECKING;
		}

		c_compiler_parser_token_next();
		token = c_compiler_parser_token_peek_next();
	}
}

void c_compiler_parser_get_datatype_tokens(c_compiler_token_t **datatype_token, c_compiler_token_t **datatype_secondary_token) {
	*datatype_token = c_compiler_parser_token_next();
	c_compiler_token_t *next_token = c_compiler_parser_token_peek_next();
	if(c_compiler_token_is_primitive_keyword(next_token)) {
		*datatype_secondary_token = next_token;
		c_compiler_parser_token_next();
	}
}

s32 c_compiler_parser_datatype_expected_for_type_string(const char *str) {
	s32 type = C_COMPILER_DATA_TYPE_EXPECT_PRIMITIVE;
	if(C_COMPILER_STRING_EQUAL(str, "union")) {
		type = C_COMPILER_DATA_TYPE_EXPECT_UNION;
	} else if(C_COMPILER_STRING_EQUAL(str, "struct")) {
		type = C_COMPILER_DATA_TYPE_EXPECT_STRUCT;
	}

	return type;
}

s32 c_compiler_parser_get_random_type_index() {
	static s32 x = 0;
	++x;
	return x;
}

c_compiler_token_t *c_compiler_parser_build_random_type_name() {
	char tmp_name[25];
	sprintf(tmp_name, "customtypename_%i", c_compiler_parser_get_random_type_index());
	char *s_val = malloc(sizeof(tmp_name));
	strncpy(s_val, tmp_name, sizeof(tmp_name));
	c_compiler_token_t *token = C_COMPILER_ALLOC(1, sizeof(c_compiler_token_t));
	token->type = C_COMPILER_TOKEN_TYPE_IDENTIFIER;
	token->s_val = s_val;
	return token;
}

s32 c_compiler_parser_get_pointer_depth() {
	s32 depth = 0;
	while(c_compiler_parser_token_next_is_operator("*")) {
		++depth;
		c_compiler_parser_token_next();
	}
	return depth;
}

boolean c_compiler_parser_datatype_is_secondary_allowed(s32 expected_type) {
	return expected_type == C_COMPILER_DATA_TYPE_EXPECT_PRIMITIVE;
}

boolean c_compiler_parser_datatype_is_secondary_allowed_for_type(const char *type) {
	return C_COMPILER_STRING_EQUAL(type, "long") || C_COMPILER_STRING_EQUAL(type, "short") || C_COMPILER_STRING_EQUAL(type, "double") || C_COMPILER_STRING_EQUAL(type, "float");
}

void c_compiler_parser_datatype_adjust_size_for_secondary(c_compiler_data_type_t *datatype, c_compiler_token_t *datatype_secondary_token) {
	if(!datatype_secondary_token) {
		return;
	}

	c_compiler_data_type_t *secondary_data_type = C_COMPILER_ALLOC(1, sizeof(c_compiler_data_type_t));
	c_compiler_parser_datatype_init_type_and_size_for_primitive(datatype_secondary_token, NULL, secondary_data_type);
	datatype->type_size += secondary_data_type->type_size;
	datatype->secondary = secondary_data_type;
	datatype->flags |= C_COMPILER_DATATYPE_FLAG_IS_SECONDARY;
}

void c_compiler_parser_datatype_init_type_and_size_for_primitive(c_compiler_token_t *datatype_token, c_compiler_token_t *datatype_secondary_token, c_compiler_data_type_t *datatype_out) {
	if(!c_compiler_parser_datatype_is_secondary_allowed_for_type(datatype_token->s_val) && datatype_secondary_token) {
		c_compiler_error(current_process, "not allowed a secondary datatype here for the given datatype %s\n", datatype_token->s_val);
	}

	if(C_COMPILER_STRING_EQUAL(datatype_token->s_val, "void")) {
		datatype_out->type = C_COMPILER_DATA_TYPE_VOID;
		datatype_out->type_size = C_COMPILER_DATA_SIZE_ZERO;
	} else if(C_COMPILER_STRING_EQUAL(datatype_token->s_val, "char")) {
		datatype_out->type = C_COMPILER_DATA_TYPE_CHAR;
		datatype_out->type_size = C_COMPILER_DATA_SIZE_BYTE;
	} else if(C_COMPILER_STRING_EQUAL(datatype_token->s_val, "short")) {
		datatype_out->type = C_COMPILER_DATA_TYPE_SHORT;
		datatype_out->type_size = C_COMPILER_DATA_SIZE_WORD;
	} else if(C_COMPILER_STRING_EQUAL(datatype_token->s_val, "int")) {
		datatype_out->type = C_COMPILER_DATA_TYPE_INTEGER;
		datatype_out->type_size = C_COMPILER_DATA_SIZE_DWORD;
	} else if(C_COMPILER_STRING_EQUAL(datatype_token->s_val, "long")) {
		datatype_out->type = C_COMPILER_DATA_TYPE_LONG;
		datatype_out->type_size = C_COMPILER_DATA_SIZE_DWORD;
	} else if(C_COMPILER_STRING_EQUAL(datatype_token->s_val, "float")) {
		datatype_out->type = C_COMPILER_DATA_TYPE_FLOAT;
		datatype_out->type_size = C_COMPILER_DATA_SIZE_DWORD;
	} else if(C_COMPILER_STRING_EQUAL(datatype_token->s_val, "double")) {
		datatype_out->type_size = C_COMPILER_DATA_TYPE_DOUBLE;
		datatype_out->type_size = C_COMPILER_DATA_SIZE_DWORD;
	} else {
		c_compiler_error(current_process, "invalid primitive datatype\n");
	}

	c_compiler_parser_datatype_adjust_size_for_secondary(datatype_out, datatype_secondary_token);
}

s32 c_compiler_parser_size_of_struct(const char *struct_name) {
	c_compiler_symbol_t *sym = c_compiler_symresolver_get_symbol(current_process, struct_name);
	if(!sym) {
		return 0;
	}

	c_assert(sym->type == C_COMPILER_SYMBOL_TYPE_NODE);
	c_compiler_node_t *node = sym->data;
	c_assert(node->type == C_COMPILER_NODE_TYPE_STRUCT);
	return node->struct_or_union.body_n->body.size;
}

s32 c_compiler_parser_size_of_union(const char *union_name) {
	c_compiler_symbol_t *sym = c_compiler_symresolver_get_symbol(current_process, union_name);
	if(!sym) {
		return 0;
	}

	c_assert(sym->type == C_COMPILER_SYMBOL_TYPE_NODE);
	c_compiler_node_t *node = sym->data;
	c_assert(node->type == C_COMPILER_NODE_TYPE_UNION);
	return node->struct_or_union.body_n->body.size;
}

void c_compiler_parser_datatype_init_type_and_size(c_compiler_token_t *datatype_token, c_compiler_token_t *datatype_secondary_token, c_compiler_data_type_t *datatype_out, s32 pointer_depth, s32 expected_type) {
	if(!c_compiler_parser_datatype_is_secondary_allowed(expected_type) && datatype_secondary_token) {
		c_compiler_error(current_process, "You provided an invalid secondary datatype\n");
	}

	switch(expected_type) {
		case C_COMPILER_DATA_TYPE_EXPECT_PRIMITIVE: {
			c_compiler_parser_datatype_init_type_and_size_for_primitive(datatype_token, datatype_secondary_token, datatype_out);
		} break;
		case C_COMPILER_DATA_TYPE_EXPECT_STRUCT: {
			datatype_out->type = C_COMPILER_DATA_TYPE_STRUCT;
			datatype_out->type_size = c_compiler_parser_size_of_struct(datatype_token->s_val);
			datatype_out->struct_node = c_compiler_struct_node_for_name(current_process, datatype_token->s_val);
		} break;
		case C_COMPILER_DATA_TYPE_EXPECT_UNION: {
			datatype_out->type = C_COMPILER_DATA_TYPE_UNION;
			datatype_out->type_size = c_compiler_parser_size_of_union(datatype_token->s_val);
			datatype_out->struct_node = c_compiler_union_node_for_name(current_process, datatype_token->s_val);
		} break;

		default: {
			c_compiler_error(current_process, "BUG: Unsupported datatype expectation\n");
		}
	}

	if(pointer_depth > 0) {
		datatype_out->flags |= C_COMPILER_DATATYPE_FLAG_IS_POINTER;
		datatype_out->pointer_depth = pointer_depth;
	}
}

void c_compiler_parser_datatype_init(c_compiler_token_t *datatype_token, c_compiler_token_t *datatype_secondary_token, c_compiler_data_type_t *datatype_out, s32 pointer_depth, s32 expected_type) {
	c_compiler_parser_datatype_init_type_and_size(datatype_token, datatype_secondary_token, datatype_out, pointer_depth, expected_type);
	datatype_out->type_str = datatype_token->s_val;

	// but why: todo
	if(C_COMPILER_STRING_EQUAL(datatype_token->s_val, "long") && datatype_secondary_token && C_COMPILER_STRING_EQUAL(datatype_secondary_token->s_val, "long")) {
		c_compiler_warning(current_process, "compiler does not support 64 bit longs, therefore long long is defaulting to 32 bits\n");
		datatype_out->type_size = C_COMPILER_DATA_SIZE_DWORD;
	}
}

void c_compiler_parser_data_type(c_compiler_data_type_t *data_type) {
	c_compiler_token_t *datatype_token = NULL;
	c_compiler_token_t *datatype_secondary_token = NULL;
	c_compiler_parser_get_datatype_tokens(&datatype_token, &datatype_secondary_token);
	s32 expected_type = c_compiler_parser_datatype_expected_for_type_string(datatype_token->s_val);
	if(c_compiler_datatype_is_struct_or_union_for_name(datatype_token->s_val)) {
		if(c_compiler_parser_token_peek_next()->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
			datatype_token = c_compiler_parser_token_next();
		} else {
			// structure has no name, generate a random one.
			datatype_token = c_compiler_parser_build_random_type_name();
			data_type->flags |= C_COMPILER_DATATYPE_FLAG_STRUCT_UNION_NO_NAME;
		}
	}

	// s32**
	s32 pointer_depth = c_compiler_parser_get_pointer_depth();
	c_compiler_parser_datatype_init(datatype_token, datatype_secondary_token, data_type, pointer_depth, expected_type);
}

void c_compiler_parse_datatype(c_compiler_data_type_t *data_type) {
	memset(data_type, 0, sizeof(c_compiler_data_type_t));
	data_type->flags |= C_COMPILER_DATATYPE_FLAG_IS_SIGNED;

	c_compiler_parser_datatype_modifiers(data_type);
	c_compiler_parser_data_type(data_type);
	c_compiler_parser_datatype_modifiers(data_type);
}

boolean parser_is_int_valid_after_datatype(c_compiler_data_type_t *data_type) {
	return data_type->type == C_COMPILER_DATA_TYPE_LONG || data_type->type == C_COMPILER_DATA_TYPE_FLOAT || data_type->type == C_COMPILER_DATA_TYPE_DOUBLE;
}

void c_compiler_parser_ignore_int(c_compiler_data_type_t *data_type) {
	if(!c_compiler_token_is_keyword(c_compiler_parser_token_peek_next(), "s32")) {
		// no integer
		return;
	}

	if(!parser_is_int_valid_after_datatype(data_type)) {
		c_compiler_error(current_process, "provided a secondary \"s32\" type. thisr its not supported\n");
	}
	c_compiler_parser_token_next();
}

void c_compiler_parser_expressionable_root(c_compiler_parser_history_t *history) {
	c_compiler_parser_expressionable(history);
	c_compiler_node_t *result_node = c_compiler_node_pop();
	c_compiler_node_push(result_node);
}

boolean c_compiler_parser_datatype_struct_node_fix(c_compiler_fixup_t *fixup) {
	c_compiler_data_type_struct_node_fix_private_t *private = c_compiler_fixup_private(fixup);
	c_compiler_data_type_t *data_type = &private->node->var.type;
	data_type->type = C_COMPILER_DATA_TYPE_STRUCT;
	data_type->type_size = c_compiler_parser_size_of_struct(data_type->type_str);
	data_type->struct_node = c_compiler_struct_node_for_name(current_process, data_type->type_str);
	if(!data_type->struct_node) {
		return c_false;
	}
	return c_true;
}

void c_compiler_parser_datatype_struct_node_end(c_compiler_fixup_t *fixup) {
	C_COMPILER_FREE(c_compiler_fixup_private(fixup));
}

void c_compiler_parser_make_variable_node(c_compiler_data_type_t *data_type, c_compiler_token_t *name_token, c_compiler_node_t *value_node) {
	const char *name_str = NULL;
	if(name_token) {
		name_str = name_token->s_val;
	}

	c_compiler_node_create(&(c_compiler_node_t) { .type = C_COMPILER_NODE_TYPE_VARIABLE, .var.name = name_str, .var.type = *data_type, .var.val = value_node });
	c_compiler_node_t *var_node = c_compiler_node_peek_or_null();
	if(var_node->var.type.type == C_COMPILER_DATA_TYPE_STRUCT && !var_node->var.type.struct_node) {
		c_compiler_data_type_struct_node_fix_private_t *private = C_COMPILER_ALLOC(1, sizeof(c_compiler_data_type_struct_node_fix_private_t));
		private->node = var_node;
		c_compiler_fixup_register(parser_fixup_sys, &(c_compiler_fixup_config_t){.fix = c_compiler_parser_datatype_struct_node_fix, .end = c_compiler_parser_datatype_struct_node_end, .user_data = private});
	}
}

void c_compiler_parser_scope_offset_for_stack(c_compiler_node_t *node, c_compiler_parser_history_t *history) {
	c_compiler_parser_scope_entity_t *last_entity = c_compiler_parser_scope_last_entity_stop_global_scope();
	boolean upward_stack = history->flags & C_COMPILER_PARSER_HISTORY_FLAG_IS_UPWARD_STACK;
	s32 offset = -c_compiler_variable_size(node);
	if(upward_stack) {
		s32 stack_addition = c_compiler_function_node_argument_stack_addition(parser_current_function);
		offset = stack_addition;
		if(last_entity) {
			offset = c_compiler_datatype_size(&c_compiler_variable_node(last_entity->node)->var.type);
		}
	}

	if(last_entity) {
		offset += c_compiler_variable_node(last_entity->node)->var.a_offset;
		if(c_compiler_variable_node_is_primitive(node)) {
			c_compiler_variable_node(node)->var.padding = c_compiler_padding(upward_stack ? offset : -offset, node->var.type.type_size);
		}
	}

	boolean first_entity = !last_entity;
	if(c_compiler_node_is_struct_or_union_variable(node) && c_compiler_variable_struct_or_union_body_node(node)->body.padded) {
		c_compiler_variable_node(node)->var.padding = c_compiler_padding(upward_stack ? offset : -offset, C_COMPILER_DATA_SIZE_DWORD);
	}
	c_compiler_variable_node(node)->var.a_offset = offset + (upward_stack ? c_compiler_variable_node(node)->var.padding : -c_compiler_variable_node(node)->var.padding);
}

void c_compiler_parser_scope_offset_for_global(c_compiler_node_t *node, c_compiler_parser_history_t *history) {}

void c_compiler_parser_scope_offset_for_structure(c_compiler_node_t *node, c_compiler_parser_history_t *history) {
	s32 offset = 0;
	c_compiler_parser_scope_entity_t *last_entity = c_compiler_parser_scope_last_entity();
	if(last_entity) {
		offset += last_entity->stack_offset + last_entity->node->var.type.type_size;
		if(c_compiler_variable_node_is_primitive(node)) {
			node->var.padding = c_compiler_padding(offset, node->var.type.type_size);
		}
		node->var.a_offset = offset + node->var.padding;
	}
}

void c_compiler_parser_scope_offset(c_compiler_node_t *node, c_compiler_parser_history_t *history) {
	if(history->flags & C_COMPILER_PARSER_HISTORY_FLAG_IS_GLOBAL_SCOPE) {
		c_compiler_parser_scope_offset_for_global(node, history);
		return;
	}

	if(history->flags & C_COMPILER_PARSER_HISTORY_FLAG_INSIDE_STRUCTURE) {
		c_compiler_parser_scope_offset_for_structure(node, history);
		return;
	}

	c_compiler_parser_scope_offset_for_stack(node, history);
}

void c_compiler_parser_make_variable_node_and_register(c_compiler_parser_history_t *history, c_compiler_data_type_t *data_type, c_compiler_token_t *name_token, c_compiler_node_t *value_node) {
	c_compiler_parser_make_variable_node(data_type, name_token, value_node);
	c_compiler_node_t *var_node = c_compiler_node_pop();

	c_compiler_parser_scope_offset(var_node, history);
	c_compiler_parser_scope_push(c_compiler_parser_new_scope_entity(var_node, var_node->var.a_offset, 0), var_node->var.type.type_size);

	c_compiler_resolver_default_new_scope_entity(current_process->resolver, var_node, var_node->var.a_offset, 0);
	c_compiler_node_push(var_node);
}

void c_compiler_parser_make_variable_list_node(c_array_t *var_list_vec) {
	c_compiler_node_create(&(c_compiler_node_t) { .type = C_COMPILER_NODE_TYPE_VARIABLE_LIST, .var_list.list = var_list_vec });
}

c_compiler_array_brackets_t *c_compiler_parser_array_brackets(c_compiler_parser_history_t *history) {
	c_compiler_array_brackets_t *brackets = c_compiler_array_brackets_new();
	while(c_compiler_parser_token_next_is_operator("[")) {
		c_compiler_parser_expect_op("[");
		if(c_compiler_token_is_symbol(c_compiler_parser_token_peek_next(), ']')) {
			c_compiler_parser_expect_sym(']');
			break;
		}

		c_compiler_parser_expressionable_root(history);
		c_compiler_parser_expect_sym(']');

		c_compiler_node_t *exp_node = c_compiler_node_pop();
		c_compiler_make_bracket_node(exp_node);

		c_compiler_node_t *bracket_node = c_compiler_node_pop();
		c_compiler_array_brackets_add(brackets, bracket_node);
	}

	return brackets;
}

void c_compiler_parser_variable(c_compiler_data_type_t *data_type, c_compiler_token_t *name_token, c_compiler_parser_history_t *history) {
	c_compiler_node_t *value_node = NULL;
	c_compiler_array_brackets_t *brackets = NULL;
	if(c_compiler_parser_token_next_is_operator("[")) {
		brackets = c_compiler_parser_array_brackets(history);
		data_type->array.brackets = brackets;
		data_type->array.size = c_compiler_array_brackets_calculate_size(data_type, brackets);
		data_type->flags |= C_COMPILER_DATATYPE_FLAG_IS_ARRAY;
	}

	if(c_compiler_parser_token_next_is_operator("=")) {
		c_compiler_parser_token_next();
		c_compiler_parser_expressionable_root(history);
		value_node = c_compiler_node_pop();
	}
	c_compiler_parser_make_variable_node_and_register(history, data_type, name_token, value_node);
}

void c_compiler_parser_function_body(c_compiler_parser_history_t *history) {
	c_compiler_parser_body(NULL, c_compiler_parser_history_down(history, history->flags | C_COMPILER_PARSER_HISTORY_FLAG_INSIDE_FUNCTION_BODY));
}

void c_compiler_parser_function(c_compiler_data_type_t *ret_type, c_compiler_token_t *name_token, c_compiler_parser_history_t *history) {
	c_array_t *arguments_vector = NULL;
	c_compiler_parser_scope_new();
	c_compiler_resolver_default_new_scope(current_process->resolver, 0);
	c_compiler_make_function_node(ret_type, name_token->s_val, NULL, NULL);
	c_compiler_node_t *function_node = c_compiler_node_peek();
	parser_current_function = function_node;
	if(c_compiler_datatype_is_struct_or_union(ret_type)) {
		function_node->func.args.stack_addition += C_COMPILER_DATA_SIZE_DWORD;
	}

	c_compiler_parser_expect_op("(");
	arguments_vector = c_compiler_parser_function_arguments(c_compiler_parser_history_begin(0));
	c_compiler_parser_expect_sym(')');

	function_node->func.args.vector = arguments_vector;
	if(c_compiler_symresolver_get_symbol_for_native_function(current_process, name_token->s_val)) {
		function_node->func.flags |= FUNCTION_NODE_FLAG_IS_NATIVE;
	}

	if(c_compiler_parser_token_next_is_symbol('{')) {
		c_compiler_parser_function_body(c_compiler_parser_history_begin(0));
		c_compiler_node_t *body_node = c_compiler_node_pop();
		function_node->func.body_n = body_node;
	} else {
		c_compiler_parser_expect_sym(';');
	}

	parser_current_function = NULL;
	c_compiler_resolver_default_finish_scope(current_process->resolver);
	c_compiler_parser_scope_finish();
}

void c_compiler_parser_symbol() {
	if(c_compiler_parser_token_next_is_symbol('{')) {
		s32 variable_size = 0;
		c_compiler_parser_history_t *history = c_compiler_parser_history_begin(C_COMPILER_PARSER_HISTORY_FLAG_IS_GLOBAL_SCOPE);
		c_compiler_parser_body(&variable_size, history);
		c_compiler_node_t *body_node = c_compiler_node_pop();
		c_compiler_node_push(body_node);
		return;
	} else if(c_compiler_parser_token_next_is_symbol(':')) {
		c_compiler_parser_label(c_compiler_parser_history_begin(0));
		return;
	}
	c_compiler_error(current_process, "invalid symbol was provided");
}

void c_compiler_parser_statement(c_compiler_parser_history_t *history) {
	if(c_compiler_parser_token_peek_next()->type == C_COMPILER_TOKEN_TYPE_KEYWORD) {
		c_compiler_parser_keyword(history);
		return;
	}

	c_compiler_parser_expressionable_root(history);
	if(c_compiler_parser_token_peek_next()->type == C_COMPILER_TOKEN_TYPE_SYMBOL && !c_compiler_token_is_symbol(c_compiler_parser_token_peek_next(), ';')) {
		c_compiler_parser_symbol();
		return;
	}
	c_compiler_parser_expect_sym(';');
}

void c_compiler_parser_append_size_for_node_struct_union(c_compiler_parser_history_t *history, s32 *_variable_size, c_compiler_node_t *node) {
	*_variable_size += c_compiler_variable_size(node);
	if(node->var.type.flags & C_COMPILER_DATATYPE_FLAG_IS_POINTER) {
		return;
	}

	c_compiler_node_t *largest_var_node = c_compiler_variable_struct_or_union_body_node(node)->body.largest_var_node;
	if(largest_var_node) {
		*_variable_size += c_compiler_align_value(*_variable_size, largest_var_node->var.type.type_size);
	}
}

void c_compiler_parser_append_size_for_node(c_compiler_parser_history_t *history, s32 *_variable_size, c_compiler_node_t *node);

void c_compiler_parser_append_size_for_variable_list(c_compiler_parser_history_t *history, s32 *variable_size, c_array_t *vec) {
	c_array_set_peek_pointer(vec, 0);
	c_compiler_node_t *node = c_array_peek_ptr(vec);
	while(node) {
		c_compiler_parser_append_size_for_node(history, variable_size, node);
		node = c_array_peek_ptr(vec);
	}
}

void c_compiler_parser_append_size_for_node(c_compiler_parser_history_t *history, s32 *_variable_size, c_compiler_node_t *node) {
	if(!node) {
		return;
	}

	if(node->type == C_COMPILER_NODE_TYPE_VARIABLE) {
		if(c_compiler_node_is_struct_or_union_variable(node)) {
			c_compiler_parser_append_size_for_node_struct_union(history, _variable_size, node);
			return;
		}

		*_variable_size += c_compiler_variable_size(node);
	} else if(node->type == C_COMPILER_NODE_TYPE_VARIABLE_LIST) {
		c_compiler_parser_append_size_for_variable_list(history, _variable_size, node->var_list.list);
	}
}

void c_compiler_parser_finalize_body(c_compiler_parser_history_t *history, c_compiler_node_t *body_node, c_array_t *body_vec, s32 *_variable_size, c_compiler_node_t *largest_align_eligible_var_node, c_compiler_node_t *largest_possible_var_node) {
	if(history->flags & C_COMPILER_PARSER_HISTORY_FLAG_INSIDE_UNION) {
		if(largest_possible_var_node) {
			*_variable_size = c_compiler_variable_size(largest_possible_var_node);
		}
	}
	s32 padding = c_compiler_compute_sum_padding(body_vec);
	*_variable_size += padding;

	if(largest_align_eligible_var_node) {
		*_variable_size = c_compiler_align_value(*_variable_size, largest_align_eligible_var_node->var.type.type_size);
	}

	boolean padded = padding != 0;
	body_node->body.largest_var_node = largest_align_eligible_var_node;
	body_node->body.padded = padded;
	body_node->body.size = *_variable_size;
	body_node->body.statements = body_vec;
}

void c_compiler_parser_body_single_statement(s32 *variable_size, c_array_t *body_vec, c_compiler_parser_history_t *history) {
	c_compiler_make_body_node(NULL, 0, c_false, NULL);
	c_compiler_node_t *body_node = c_compiler_node_pop();
	body_node->binded.owner = parser_current_body;
	parser_current_body = body_node;
	c_compiler_node_t *stmt_node = NULL;
	c_compiler_parser_statement(c_compiler_parser_history_down(history, history->flags));
	stmt_node = c_compiler_node_pop();
	c_array_push(body_vec, &stmt_node);

	c_compiler_parser_append_size_for_node(history, variable_size, stmt_node);
	c_compiler_node_t *largest_var_node = NULL;
	if(stmt_node->type == C_COMPILER_NODE_TYPE_VARIABLE) {
		largest_var_node = stmt_node;
	}

	c_compiler_parser_finalize_body(history, body_node, body_vec, variable_size, largest_var_node, largest_var_node);
	parser_current_body = body_node->binded.function;
	c_compiler_node_push(body_node);
}

void c_compiler_parser_body_multiple_statements(s32 *variable_size, c_array_t *body_vec, c_compiler_parser_history_t *history) {
	c_compiler_make_body_node(NULL, 0, c_false, NULL);
	c_compiler_node_t *body_node = c_compiler_node_pop();
	body_node->binded.owner = parser_current_body;
	parser_current_body = body_node;

	c_compiler_node_t *stmt_node = NULL;
	c_compiler_node_t *largest_possible_var_node = NULL;
	c_compiler_node_t *largest_align_eligible_var_node = NULL;

	c_compiler_parser_expect_sym('{');

	while(!c_compiler_parser_token_next_is_symbol('}')) {
		c_compiler_parser_statement(c_compiler_parser_history_down(history, history->flags));
		stmt_node = c_compiler_node_pop();
		if(stmt_node->type == C_COMPILER_NODE_TYPE_VARIABLE) {
			if(!largest_possible_var_node || (largest_possible_var_node->var.type.type_size <= stmt_node->var.type.type_size)) {
				largest_possible_var_node = stmt_node;
			}

			if(c_compiler_variable_node_is_primitive(stmt_node)) {
				if(!largest_align_eligible_var_node || (largest_align_eligible_var_node->var.type.type_size <= stmt_node->var.type.type_size)) {
					largest_align_eligible_var_node = stmt_node;
				}
			}
		}

		c_array_push(body_vec, &stmt_node);

		c_compiler_parser_append_size_for_node(history, variable_size, c_compiler_variable_node_or_list(stmt_node));
	}

	c_compiler_parser_expect_sym('}');

	c_compiler_parser_finalize_body(history, body_node, body_vec, variable_size, largest_align_eligible_var_node, largest_possible_var_node);
	parser_current_body = body_node->binded.owner;

	c_compiler_node_push(body_node);
}

void c_compiler_parser_body(s32 *variable_size, c_compiler_parser_history_t *history) {
	c_compiler_parser_scope_new();
	c_compiler_resolver_default_new_scope(current_process->resolver, 0);
	s32 tmp_size = 0x00;
	if(!variable_size) {
		variable_size = &tmp_size;
	}

	c_array_t *body_vec = c_array_create(sizeof(c_compiler_node_t *));
	if(!c_compiler_parser_token_next_is_symbol('{')) {
		c_compiler_parser_body_single_statement(variable_size, body_vec, history);
		c_compiler_resolver_default_finish_scope(current_process->resolver);
		c_compiler_parser_scope_finish();
		return;
	}

	c_compiler_parser_body_multiple_statements(variable_size, body_vec, history);
	c_compiler_resolver_default_finish_scope(current_process->resolver);
	c_compiler_parser_scope_finish();

	if(variable_size) {
		if(history->flags & C_COMPILER_PARSER_HISTORY_FLAG_INSIDE_FUNCTION_BODY) {
			parser_current_function->func.stack_size += *variable_size;
		}
	}
}

void c_compiler_parser_struct_no_new_scope(c_compiler_data_type_t *data_type, boolean is_forward_declaration) {
	c_compiler_node_t *body_node = NULL;
	s32 body_variable_size = 0;

	if(!is_forward_declaration) {
		c_compiler_parser_body(&body_variable_size, c_compiler_parser_history_begin(C_COMPILER_PARSER_HISTORY_FLAG_INSIDE_STRUCTURE));
		body_node = c_compiler_node_pop();
	}

	c_compiler_make_struct_node(data_type->type_str, body_node);
	c_compiler_node_t *struct_node = c_compiler_node_pop();
	if(body_node) {
		data_type->type_size = body_node->body.size;
	}

	data_type->struct_node = struct_node;

	if(c_compiler_token_is_identifier(c_compiler_parser_token_peek_next())) {
		c_compiler_token_t *var_name = c_compiler_parser_token_next();
		struct_node->flags |= C_COMPILER_NODE_FLAG_HAS_VARIABLE_COMBINED;
		if(data_type->flags & C_COMPILER_DATATYPE_FLAG_STRUCT_UNION_NO_NAME) {
			data_type->type_str = var_name->s_val;
			data_type->flags &= ~C_COMPILER_DATATYPE_FLAG_STRUCT_UNION_NO_NAME;
			struct_node->struct_or_union.name = var_name->s_val;
		}

		c_compiler_parser_make_variable_node_and_register(c_compiler_parser_history_begin(0), data_type, var_name, NULL);
		struct_node->struct_or_union.var = c_compiler_node_pop();
	}

	c_compiler_parser_expect_sym(';');
	c_compiler_node_push(struct_node);
}

void c_compiler_parser_union_no_scope(c_compiler_data_type_t *data_type, boolean is_forward_declaration) {
	c_compiler_node_t *body_node = NULL;
	s32 body_variable_size = 0;
	if(!is_forward_declaration) {
		c_compiler_parser_body(&body_variable_size, c_compiler_parser_history_begin(C_COMPILER_PARSER_HISTORY_FLAG_INSIDE_UNION));
		body_node = c_compiler_node_pop();
	}

	c_compiler_make_union_node(data_type->type_str, body_node);
	c_compiler_node_t *union_node = c_compiler_node_pop();
	if(body_node) {
		data_type->type_size = body_node->body.size;
	}

	if(c_compiler_parser_token_peek_next()->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
		c_compiler_token_t *var_name = c_compiler_parser_token_next();
		union_node->flags |= C_COMPILER_NODE_FLAG_HAS_VARIABLE_COMBINED;
		c_compiler_parser_make_variable_node_and_register(c_compiler_parser_history_begin(0), data_type, var_name, NULL);
		union_node->struct_or_union.var = c_compiler_node_pop();
	}

	c_compiler_parser_expect_sym(';');
	c_compiler_node_push(union_node);
}

void c_compiler_parser_union(c_compiler_data_type_t *data_type) {
	boolean is_forward_declaration = !c_compiler_token_is_symbol(c_compiler_parser_token_peek_next(), '{');
	if(!is_forward_declaration) {
		c_compiler_parser_scope_new();
		c_compiler_resolver_default_new_scope(current_process->resolver, 0);
	}
	c_compiler_parser_union_no_scope(data_type, is_forward_declaration);

	if(!is_forward_declaration) {
		c_compiler_resolver_default_finish_scope(current_process->resolver);
		c_compiler_parser_scope_finish();
	}
}

void c_compiler_parser_struct(c_compiler_data_type_t *data_type) {
	boolean is_forward_declaration = !c_compiler_token_is_symbol(c_compiler_parser_token_peek_next(), '{');
	if(!is_forward_declaration) {
		c_compiler_parser_scope_new();
		c_compiler_resolver_default_new_scope(current_process->resolver, 0);
	}
	c_compiler_parser_struct_no_new_scope(data_type, is_forward_declaration);

	if(!is_forward_declaration) {
		c_compiler_resolver_default_finish_scope(current_process->resolver);
		c_compiler_parser_scope_finish();
	}
}

void c_compiler_parser_struct_or_union(c_compiler_data_type_t *data_type) {
	switch(data_type->type) {
		case C_COMPILER_DATA_TYPE_STRUCT: {
			c_compiler_parser_struct(data_type);
		} break;
		case C_COMPILER_DATA_TYPE_UNION: {
			c_compiler_parser_union(data_type);
		} break;
		default: {
			c_compiler_error(current_process, "provided datatype is not a structure or union\n");
		}
	}
}

void c_compiler_parser_token_read_dots(s32 amount) {
	for(s32 i = 0; i < amount; ++i) {
		c_compiler_parser_expect_op(".");
	}
}

void c_compiler_parser_variable_full(c_compiler_parser_history_t *history) {
	c_compiler_data_type_t data_type = {0};
	c_compiler_parser_data_type(&data_type);

	c_compiler_token_t *name_token = NULL;
	if(c_compiler_parser_token_peek_next()->type == C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
		name_token = c_compiler_parser_token_next();
	}
	c_compiler_parser_variable(&data_type, name_token, history);
}

c_array_t *c_compiler_parser_function_arguments(c_compiler_parser_history_t *history) {
	c_compiler_parser_scope_new();
	c_array_t *arguments_vec = c_array_create(sizeof(c_compiler_node_t *));
	while(!c_compiler_parser_token_next_is_symbol(')')) {
		if(c_compiler_parser_token_next_is_operator(".")) {
			c_compiler_parser_token_read_dots(3);
			c_compiler_parser_scope_finish();
			return arguments_vec;
		}

		c_compiler_parser_variable_full(c_compiler_parser_history_down(history, history->flags | C_COMPILER_PARSER_HISTORY_FLAG_IS_UPWARD_STACK));
		c_compiler_node_t *argument_node = c_compiler_node_pop();
		c_array_push(arguments_vec, &argument_node);

		if(!c_compiler_parser_token_next_is_operator(",")) {
			break;
		}
		c_compiler_parser_token_next();
	}

	c_compiler_parser_scope_finish();
	return arguments_vec;
}

void c_compiler_parser_forward_declaration(c_compiler_data_type_t *data_type) {
	c_compiler_parser_struct(data_type);
}

void c_compiler_parser_variable_function_or_struct_union(c_compiler_parser_history_t *history) {
	c_compiler_data_type_t data_type;
	c_compiler_parser_data_type(&data_type);

	if(c_compiler_datatype_is_struct_or_union(&data_type) && c_compiler_parser_token_next_is_symbol('{')) {
		c_compiler_parser_struct_or_union(&data_type);

		c_compiler_node_t *su_node = c_compiler_node_pop();
		c_compiler_symresolver_build_for_node(current_process, su_node);
		c_compiler_node_push(su_node);
		return;
	}

	if(c_compiler_parser_token_next_is_symbol(';')) {
		c_compiler_parser_forward_declaration(&data_type);
		return;
	}

	c_compiler_parser_ignore_int(&data_type);
	c_compiler_token_t *name_token = c_compiler_parser_token_next();
	if(name_token->type != C_COMPILER_TOKEN_TYPE_IDENTIFIER) {
		c_compiler_error(current_process, "expected a valid name for the given variable declaration\n");
	}

	if(c_compiler_parser_token_next_is_operator("(")) {
		c_compiler_parser_function(&data_type, name_token, history);
		return;
	}

	c_compiler_parser_variable(&data_type, name_token, history);
	if(c_compiler_token_is_operator(c_compiler_parser_token_peek_next(), ",")) {
		c_array_t *var_list = c_array_create(sizeof(c_compiler_node_t *));
		c_compiler_node_t *var_node = c_compiler_node_pop();
		c_array_push(var_list, &var_node);
		while(c_compiler_token_is_operator(c_compiler_parser_token_peek_next(), ",")) {
			c_compiler_parser_token_next();
			name_token = c_compiler_parser_token_next();
			c_compiler_parser_variable(&data_type, name_token, history);
			var_node = c_compiler_node_pop();
			c_array_push(var_list, &var_node);
		}
		c_compiler_parser_make_variable_list_node(var_list);
	}

	c_compiler_parser_expect_sym(';');
}

void c_compiler_parser_if_stmt(c_compiler_parser_history_t *history);

c_compiler_node_t *c_compiler_parser_else(c_compiler_parser_history_t *history) {
	s32 var_size = 0;
	c_compiler_parser_body(&var_size, history);
	c_compiler_node_t *body_node = c_compiler_node_pop();
	c_compiler_make_else_node(body_node);
	return c_compiler_node_pop();
}

c_compiler_node_t *c_compiler_parser_else_or_else_if(c_compiler_parser_history_t *history) {
	c_compiler_node_t *node = NULL;
	if(c_compiler_parser_token_next_is_keyword("else")) {
		c_compiler_parser_token_next();

		if(c_compiler_parser_token_next_is_keyword("if")) {
			c_compiler_parser_if_stmt(c_compiler_parser_history_down(history, 0));
			node = c_compiler_node_pop();
			return node;
		}
		node = c_compiler_parser_else(c_compiler_parser_history_down(history, 0));
	}
	return node;
}

void c_compiler_parser_if_stmt(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_keyword("if");
	c_compiler_parser_expect_op("(");
	c_compiler_parser_expressionable_root(history);
	c_compiler_parser_expect_sym(')');

	c_compiler_node_t *cond_node = c_compiler_node_pop();
	s32 var_size = 0;
	c_compiler_parser_body(&var_size, history);
	c_compiler_node_t *body_node = c_compiler_node_pop();
	c_compiler_make_if_node(cond_node, body_node, c_compiler_parser_else_or_else_if(history));
}

void c_compiler_parser_keyword_parentheses_expression(const char *keyword) {
	c_compiler_parser_expect_keyword(keyword);
	c_compiler_parser_expect_op("(");
	c_compiler_parser_expressionable_root(c_compiler_parser_history_begin(0));
	c_compiler_parser_expect_sym(')');
}

void c_compiler_parser_default(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_keyword("default");
	c_compiler_parser_expect_sym(':');
	c_compiler_make_default_node();
	history->switch_stmt.case_data->has_default_case = c_true;
}

void c_compiler_parser_case(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_keyword("case");
	c_compiler_parser_expressionable_root(history);
	c_compiler_node_t *case_exp_node = c_compiler_node_pop();
	c_compiler_parser_expect_sym(':');
	c_compiler_make_case_node(case_exp_node);

	if(case_exp_node->type != C_COMPILER_NODE_TYPE_NUMBER) {
		c_compiler_error(current_process, "structs are limited to numbers. todo: enums\n");
	}

	c_compiler_node_t *case_node = c_compiler_node_peek();
	c_compiler_parser_register_case(history, case_node);
}

void c_compiler_parser_switch(c_compiler_parser_history_t *history) {
	c_compiler_parser_history_switch_t switch_stmt = c_compiler_parser_new_switch_statement(history);
	c_compiler_parser_keyword_parentheses_expression("switch");
	c_compiler_node_t *switch_exp_node = c_compiler_node_pop();
	s32 variable_size = 0;
	c_compiler_parser_body(&variable_size, history);
	c_compiler_node_t *body_node = c_compiler_node_pop();
	// Make the switch node
	c_compiler_make_switch_node(switch_exp_node, body_node, switch_stmt.case_data->cases, switch_stmt.case_data->has_default_case);
	c_compiler_parser_end_switch_statement(&switch_stmt);
}

void c_compiler_parser_do_while(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_keyword("do");
	s32 var_size = 0;
	c_compiler_parser_body(&var_size, history);
	c_compiler_node_t *body_node = c_compiler_node_pop();
	c_compiler_parser_keyword_parentheses_expression("while");
	c_compiler_node_t *exp_node = c_compiler_node_pop();
	c_compiler_parser_expect_sym(';');
	c_compiler_make_do_while_node(body_node, exp_node);
}

void c_compiler_parser_while(c_compiler_parser_history_t *history) {
	c_compiler_parser_keyword_parentheses_expression("while");
	c_compiler_node_t *exp_node = c_compiler_node_pop();
	s32 variable_size = 0;
	c_compiler_parser_body(&variable_size, history);
	c_compiler_node_t *body_node = c_compiler_node_pop();
	c_compiler_make_while_node(exp_node, body_node);
}

boolean c_compiler_parser_for_loop_part(c_compiler_parser_history_t *history) {
	if(c_compiler_parser_token_next_is_symbol(';')) {
		c_compiler_parser_token_next();
		return c_false;
	}

	c_compiler_parser_expressionable_root(history);
	c_compiler_parser_expect_sym(';');
	return c_true;
}

boolean c_compiler_parser_for_loop_part_loop(c_compiler_parser_history_t *history) {
	if(c_compiler_parser_token_next_is_symbol(')')) {
		return c_false;
	}
	c_compiler_parser_expressionable_root(history);
	return c_true;
}

void c_compiler_parser_for_stmt(c_compiler_parser_history_t *history) {
	c_compiler_node_t *init_node = NULL;
	c_compiler_node_t *cond_node = NULL;
	c_compiler_node_t *loop_node = NULL;
	c_compiler_node_t *body_node = NULL;

	c_compiler_parser_expect_keyword("for");
	c_compiler_parser_expect_op("(");
	if(c_compiler_parser_for_loop_part(history)) {
		init_node = c_compiler_node_pop();
	}

	if(c_compiler_parser_for_loop_part(history)) {
		cond_node = c_compiler_node_pop();
	}

	if(c_compiler_parser_for_loop_part_loop(history)) {
		loop_node = c_compiler_node_pop();
	}

	c_compiler_parser_expect_sym(')');

	s32 variable_size = 0;
	c_compiler_parser_body(&variable_size, history);
	body_node = c_compiler_node_pop();
	c_compiler_make_for_node(init_node, cond_node, loop_node, body_node);
}

void c_compiler_parser_return(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_keyword("return");

	if(c_compiler_parser_token_next_is_symbol(';')) {
		c_compiler_parser_expect_sym(';');
		c_compiler_make_return_node(NULL);
		return;
	}

	c_compiler_parser_expressionable_root(history);
	c_compiler_node_t *exp_node = c_compiler_node_pop();
	c_compiler_make_return_node(exp_node);
	c_compiler_parser_expect_sym(';');
}

void c_compiler_parser_continue(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_keyword("continue");
	c_compiler_parser_expect_sym(';');
	c_compiler_make_continue_node();
}

void c_compiler_parser_break(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_keyword("break");
	c_compiler_parser_expect_sym(';');
	c_compiler_make_break_node();
}

void c_compiler_parser_goto(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_keyword("goto");
	c_compiler_parser_identifier(c_compiler_parser_history_begin(0));
	c_compiler_parser_expect_sym(';');

	c_compiler_node_t *label_node = c_compiler_node_pop();
	c_compiler_make_goto_node(label_node);
}

void c_compiler_parser_label(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_sym(':');

	c_compiler_node_t *label_name_node = c_compiler_node_pop();
	if(label_name_node->type != C_COMPILER_NODE_TYPE_IDENTIFIER) {
		c_compiler_error(current_process, "expected ident for label");
	}

	c_compiler_make_label_node(label_name_node);
}

void c_compiler_parser_for_tenary(c_compiler_parser_history_t *history) {
	c_compiler_node_t *condition_node = c_compiler_node_pop();
	c_compiler_parser_expect_op("?");
	c_compiler_parser_expressionable_root(c_compiler_parser_history_down(history, C_COMPILER_PARSER_HISTORY_FLAG_PARENTHESES_IS_NOT_A_FUNCTION_CALL));
	c_compiler_node_t *true_result_node = c_compiler_node_pop();
	c_compiler_parser_expect_sym(':');
	c_compiler_parser_expressionable_root(c_compiler_parser_history_down(history, C_COMPILER_PARSER_HISTORY_FLAG_PARENTHESES_IS_NOT_A_FUNCTION_CALL));
	c_compiler_node_t *false_result_node = c_compiler_node_pop();
	c_compiler_make_tenary_node(true_result_node, false_result_node);
	c_compiler_node_t *tenary_node = c_compiler_node_pop();
	c_compiler_make_exp_node(condition_node, tenary_node, "?");
}

void c_compiler_parser_sizeof(c_compiler_parser_history_t *history) {
	c_compiler_parser_expect_keyword("sizeof");
	c_compiler_parser_expect_op("(");
	c_compiler_data_type_t data_type;
	c_compiler_parser_data_type(&data_type);
	c_compiler_node_create(&(c_compiler_node_t) { C_COMPILER_NODE_TYPE_NUMBER, .ll_num = c_compiler_datatype_size(&data_type) });
	c_compiler_parser_expect_sym(')');
}

void c_compiler_parser_keyword(c_compiler_parser_history_t *history) {
	c_compiler_token_t *token = c_compiler_parser_token_peek_next();
	if(C_COMPILER_STRING_EQUAL(token->s_val, "sizeof")) {
		c_compiler_parser_sizeof(history);
		return;
	}

	if(c_compiler_parser_is_keyword_variable_modifier(token->s_val) || c_compiler_lexical_keyword_is_datatype(token->s_val)) {
		c_compiler_parser_variable_function_or_struct_union(history);
		return;
	}

	if(C_COMPILER_STRING_EQUAL(token->s_val, "break")) {
		c_compiler_parser_break(history);
		return;
	} else if(C_COMPILER_STRING_EQUAL(token->s_val, "continue")) {
		c_compiler_parser_continue(history);
		return;
	} else if(C_COMPILER_STRING_EQUAL(token->s_val, "return")) {
		c_compiler_parser_return(history);
		return;
	} else if(C_COMPILER_STRING_EQUAL(token->s_val, "if")) {
		c_compiler_parser_if_stmt(history);
		return;
	} else if(C_COMPILER_STRING_EQUAL(token->s_val, "for")) {
		c_compiler_parser_for_stmt(history);
		return;
	} else if(C_COMPILER_STRING_EQUAL(token->s_val, "while")) {
		c_compiler_parser_while(history);
		return;
	} else if(C_COMPILER_STRING_EQUAL(token->s_val, "do")) {
		c_compiler_parser_do_while(history);
		return;
	} else if(C_COMPILER_STRING_EQUAL(token->s_val, "switch")) {
		c_compiler_parser_switch(history);
		return;
	} else if(C_COMPILER_STRING_EQUAL(token->s_val, "goto")) {
		c_compiler_parser_goto(history);
		return;
	} else if(C_COMPILER_STRING_EQUAL(token->s_val, "case")) {
		c_compiler_parser_case(history);
		return;
	} else if(C_COMPILER_STRING_EQUAL(token->s_val, "default")) {
		c_compiler_parser_default(history);
		return;
	}

	c_compiler_error(current_process, "invalid keyword\n");
}

void c_compiler_parser_string(c_compiler_parser_history_t *history) {
	c_compiler_parser_single_token_to_node();
}

s32 c_compiler_parser_expressionable_single(c_compiler_parser_history_t *history) {
	c_compiler_token_t *token = c_compiler_parser_token_peek_next();
	if(!token) {
		return -1;
	}

	history->flags |= C_COMPILER_NODE_FLAG_INSIDE_EXPRESSION;
	s32 res = -1;
	switch(token->type) {
		case C_COMPILER_TOKEN_TYPE_NUMBER: {
			c_compiler_parser_single_token_to_node();
			res = 0;
		} break;
		case C_COMPILER_TOKEN_TYPE_IDENTIFIER: {
			c_compiler_parser_identifier(history);
			res = 0;
		} break;
		case C_COMPILER_TOKEN_TYPE_OPERATOR: {
			res = c_compiler_parser_exp(history);
		} break;
		case C_COMPILER_TOKEN_TYPE_KEYWORD: {
			c_compiler_parser_keyword(history);
			res = 0;
		} break;
		case C_COMPILER_TOKEN_TYPE_STRING: {
			c_compiler_parser_string(history);
			res = 0;
		} break;
	}
	return res;
}

void c_compiler_parser_expressionable(c_compiler_parser_history_t *history) {
	while(c_compiler_parser_expressionable_single(history) == 0) {}
}

void c_compiler_parser_keyword_for_global() {
	c_compiler_parser_keyword(c_compiler_parser_history_begin(C_COMPILER_PARSER_HISTORY_FLAG_IS_GLOBAL_SCOPE));
	c_compiler_node_t *node = c_compiler_node_pop();
	switch(node->type) {
		case C_COMPILER_NODE_TYPE_VARIABLE:
		case C_COMPILER_NODE_TYPE_FUNCTION:
		case C_COMPILER_NODE_TYPE_STRUCT:
		case C_COMPILER_NODE_TYPE_UNION: {
			c_compiler_symresolver_build_for_node(current_process, node);
		}break;
	}
	c_compiler_node_push(node);
}

s32 c_compiler_parser_next() {
	c_compiler_token_t *token = c_compiler_parser_token_peek_next();
	if(!token) {
		return -1;
	}

	s32 res = 0;
	switch(token->type) {
		case C_COMPILER_TOKEN_TYPE_NUMBER:
		case C_COMPILER_TOKEN_TYPE_IDENTIFIER:
		case C_COMPILER_TOKEN_TYPE_STRING: {
			c_compiler_parser_expressionable(c_compiler_parser_history_begin(0));
		} break;
		case C_COMPILER_TOKEN_TYPE_KEYWORD: {
			c_compiler_parser_keyword_for_global();
		} break;
		case C_COMPILER_TOKEN_TYPE_SYMBOL: {
			c_compiler_parser_symbol();
		} break;
	}
	return 0;
}

s32 c_compiler_parser(c_compiler_process_t *process) {
	c_compiler_scope_create_root(process);
	current_process = process;
	parser_last_token = NULL;
	c_compiler_node_set_array(process->nodes, process->node_tree);
	parser_blank_node = c_compiler_node_create(&(c_compiler_node_t) { .type = C_COMPILER_NODE_TYPE_BLANK });
	parser_fixup_sys = c_compiler_fixup_sys_new();

	c_compiler_node_t *node = NULL;
	c_array_set_peek_pointer(process->tokens, 0);
	while(c_compiler_parser_next() == 0) {
		// at this point, this is the 'root' of the ast
		node = c_compiler_node_peek();
		c_array_push(process->node_tree, &node);
	}

	c_assert(c_compiler_fixups_resolve(parser_fixup_sys));
	c_compiler_scope_free_root(process);

	return C_COMPILER_PARSE_OK;
}