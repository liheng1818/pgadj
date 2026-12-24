/* A Bison parser, made by GNU Bison 3.8.2.  */

/* Skeleton implementation for Bison GLR parsers in C

   Copyright (C) 2002-2015, 2018-2021 Free Software Foundation, Inc.

   This program is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
   (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <https://www.gnu.org/licenses/>.  */

/* As a special exception, you may create a larger work that contains
   part or all of the Bison parser skeleton and distribute that work
   under terms of your choice, so long as that work isn't itself a
   parser generator using the skeleton or a modified version thereof
   as a parser skeleton.  Alternatively, if you modify or redistribute
   the parser skeleton itself, you may (at your option) remove this
   special exception, which will cause the skeleton and the resulting
   Bison output files to be licensed under the GNU General Public
   License without this special exception.

   This special exception was added by the Free Software Foundation in
   version 2.2 of Bison.  */

/* C GLR parser skeleton written by Paul Hilfinger.  */

/* DO NOT RELY ON FEATURES THAT ARE NOT DOCUMENTED in the manual,
   especially those whose name start with YY_ or yy_.  They are
   private implementation details that can be changed or removed.  */

/* Identify Bison output, and Bison version.  */
#define YYBISON 30802

/* Bison version string.  */
#define YYBISON_VERSION "3.8.2"

/* Skeleton name.  */
#define YYSKELETON_NAME "glr.c"

/* Pure parsers.  */
#define YYPURE 1




/* Substitute the variable and function names.  */
#define yyparse cypher_yyparse
#define yylex   cypher_yylex
#define yyerror cypher_yyerror
#define yydebug cypher_yydebug

/* First part of user prologue.  */
#line 1 "src/backend/cypher_gram.y"

/*
 * Licensed to the Apache Software Foundation (ASF) under one
 * or more contributor license agreements.  See the NOTICE file
 * distributed with this work for additional information
 * regarding copyright ownership.  The ASF licenses this file
 * to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance
 * with the License.  You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 * KIND, either express or implied.  See the License for the
 * specific language governing permissions and limitations
 * under the License.
 */

#include "postgres.h"

#include "nodes/makefuncs.h"
#include "nodes/nodeFuncs.h"
#include "parser/parser.h"

#include "parser/cypher_gram.h"
#include "parser/cypher_parse_node.h"
#include "parser/scansup.h"
#include "utils/agtype.h"

/* override the default action for locations */
#define YYLLOC_DEFAULT(current, rhs, n) \
    do \
    { \
        if ((n) > 0) \
            current = YYRHSLOC(rhs, 1); \
        else \
            current = -1; \
    } while (0)

#define YYMALLOC palloc
#define YYFREE pfree

/* Helper macro for keyword string duplication */
#define KEYWORD_STRDUP(kw) pnstrdup((kw), strlen(kw))

#line 110 "src/backend/cypher_gram.c"

# ifndef YY_CAST
#  ifdef __cplusplus
#   define YY_CAST(Type, Val) static_cast<Type> (Val)
#   define YY_REINTERPRET_CAST(Type, Val) reinterpret_cast<Type> (Val)
#  else
#   define YY_CAST(Type, Val) ((Type) (Val))
#   define YY_REINTERPRET_CAST(Type, Val) ((Type) (Val))
#  endif
# endif
# ifndef YY_NULLPTR
#  if defined __cplusplus
#   if 201103L <= __cplusplus
#    define YY_NULLPTR nullptr
#   else
#    define YY_NULLPTR 0
#   endif
#  else
#   define YY_NULLPTR ((void*)0)
#  endif
# endif

#include "cypher_gram_def.h"

/* Symbol kind.  */
enum yysymbol_kind_t
{
  YYSYMBOL_YYEMPTY = -2,
  YYSYMBOL_YYEOF = 0,                      /* "end of file"  */
  YYSYMBOL_YYerror = 1,                    /* error  */
  YYSYMBOL_YYUNDEF = 2,                    /* "invalid token"  */
  YYSYMBOL_INTEGER = 3,                    /* INTEGER  */
  YYSYMBOL_DECIMAL = 4,                    /* DECIMAL  */
  YYSYMBOL_STRING = 5,                     /* STRING  */
  YYSYMBOL_IDENTIFIER = 6,                 /* IDENTIFIER  */
  YYSYMBOL_PARAMETER = 7,                  /* PARAMETER  */
  YYSYMBOL_BQIDENT = 8,                    /* BQIDENT  */
  YYSYMBOL_OP = 9,                         /* OP  */
  YYSYMBOL_CHAR = 10,                      /* CHAR  */
  YYSYMBOL_NOT_EQ = 11,                    /* NOT_EQ  */
  YYSYMBOL_LT_EQ = 12,                     /* LT_EQ  */
  YYSYMBOL_GT_EQ = 13,                     /* GT_EQ  */
  YYSYMBOL_DOT_DOT = 14,                   /* DOT_DOT  */
  YYSYMBOL_TYPECAST = 15,                  /* TYPECAST  */
  YYSYMBOL_PLUS_EQ = 16,                   /* PLUS_EQ  */
  YYSYMBOL_ALL = 17,                       /* ALL  */
  YYSYMBOL_ANALYZE = 18,                   /* ANALYZE  */
  YYSYMBOL_AND = 19,                       /* AND  */
  YYSYMBOL_ANY_P = 20,                     /* ANY_P  */
  YYSYMBOL_AS = 21,                        /* AS  */
  YYSYMBOL_ASC = 22,                       /* ASC  */
  YYSYMBOL_ASCENDING = 23,                 /* ASCENDING  */
  YYSYMBOL_BY = 24,                        /* BY  */
  YYSYMBOL_CALL = 25,                      /* CALL  */
  YYSYMBOL_CASE = 26,                      /* CASE  */
  YYSYMBOL_COALESCE = 27,                  /* COALESCE  */
  YYSYMBOL_CONTAINS = 28,                  /* CONTAINS  */
  YYSYMBOL_COUNT = 29,                     /* COUNT  */
  YYSYMBOL_CREATE = 30,                    /* CREATE  */
  YYSYMBOL_DELETE = 31,                    /* DELETE  */
  YYSYMBOL_DESC = 32,                      /* DESC  */
  YYSYMBOL_DESCENDING = 33,                /* DESCENDING  */
  YYSYMBOL_DETACH = 34,                    /* DETACH  */
  YYSYMBOL_DISTINCT = 35,                  /* DISTINCT  */
  YYSYMBOL_ELSE = 36,                      /* ELSE  */
  YYSYMBOL_END_P = 37,                     /* END_P  */
  YYSYMBOL_ENDS = 38,                      /* ENDS  */
  YYSYMBOL_EXISTS = 39,                    /* EXISTS  */
  YYSYMBOL_EXPLAIN = 40,                   /* EXPLAIN  */
  YYSYMBOL_FALSE_P = 41,                   /* FALSE_P  */
  YYSYMBOL_IN = 42,                        /* IN  */
  YYSYMBOL_IS = 43,                        /* IS  */
  YYSYMBOL_LIMIT = 44,                     /* LIMIT  */
  YYSYMBOL_MATCH = 45,                     /* MATCH  */
  YYSYMBOL_MERGE = 46,                     /* MERGE  */
  YYSYMBOL_NONE = 47,                      /* NONE  */
  YYSYMBOL_NOT = 48,                       /* NOT  */
  YYSYMBOL_NULL_P = 49,                    /* NULL_P  */
  YYSYMBOL_ON = 50,                        /* ON  */
  YYSYMBOL_OPERATOR = 51,                  /* OPERATOR  */
  YYSYMBOL_OPTIONAL = 52,                  /* OPTIONAL  */
  YYSYMBOL_OR = 53,                        /* OR  */
  YYSYMBOL_ORDER = 54,                     /* ORDER  */
  YYSYMBOL_REDUCE = 55,                    /* REDUCE  */
  YYSYMBOL_REMOVE = 56,                    /* REMOVE  */
  YYSYMBOL_RETURN = 57,                    /* RETURN  */
  YYSYMBOL_SET = 58,                       /* SET  */
  YYSYMBOL_SINGLE = 59,                    /* SINGLE  */
  YYSYMBOL_SKIP = 60,                      /* SKIP  */
  YYSYMBOL_STARTS = 61,                    /* STARTS  */
  YYSYMBOL_THEN = 62,                      /* THEN  */
  YYSYMBOL_TRUE_P = 63,                    /* TRUE_P  */
  YYSYMBOL_UNION = 64,                     /* UNION  */
  YYSYMBOL_UNWIND = 65,                    /* UNWIND  */
  YYSYMBOL_VERBOSE = 66,                   /* VERBOSE  */
  YYSYMBOL_WHEN = 67,                      /* WHEN  */
  YYSYMBOL_WHERE = 68,                     /* WHERE  */
  YYSYMBOL_WITH = 69,                      /* WITH  */
  YYSYMBOL_XOR = 70,                       /* XOR  */
  YYSYMBOL_YIELD = 71,                     /* YIELD  */
  YYSYMBOL_72_ = 72,                       /* '='  */
  YYSYMBOL_73_ = 73,                       /* '<'  */
  YYSYMBOL_74_ = 74,                       /* '>'  */
  YYSYMBOL_75_ = 75,                       /* '+'  */
  YYSYMBOL_76_ = 76,                       /* '-'  */
  YYSYMBOL_77_ = 77,                       /* '*'  */
  YYSYMBOL_78_ = 78,                       /* '/'  */
  YYSYMBOL_79_ = 79,                       /* '%'  */
  YYSYMBOL_80_ = 80,                       /* '^'  */
  YYSYMBOL_UNARY_MINUS = 81,               /* UNARY_MINUS  */
  YYSYMBOL_EQ_TILDE = 82,                  /* EQ_TILDE  */
  YYSYMBOL_83_ = 83,                       /* '['  */
  YYSYMBOL_84_ = 84,                       /* ']'  */
  YYSYMBOL_85_ = 85,                       /* '('  */
  YYSYMBOL_86_ = 86,                       /* ')'  */
  YYSYMBOL_87_ = 87,                       /* '.'  */
  YYSYMBOL_ACCESS_PATH = 88,               /* ACCESS_PATH  */
  YYSYMBOL_89_ = 89,                       /* ','  */
  YYSYMBOL_90_ = 90,                       /* ';'  */
  YYSYMBOL_91_ = 91,                       /* ':'  */
  YYSYMBOL_92_ = 92,                       /* '|'  */
  YYSYMBOL_93_ = 93,                       /* '{'  */
  YYSYMBOL_94_ = 94,                       /* '}'  */
  YYSYMBOL_YYACCEPT = 95,                  /* $accept  */
  YYSYMBOL_stmt = 96,                      /* stmt  */
  YYSYMBOL_cypher_stmt = 97,               /* cypher_stmt  */
  YYSYMBOL_call_stmt = 98,                 /* call_stmt  */
  YYSYMBOL_yield_item_list = 99,           /* yield_item_list  */
  YYSYMBOL_yield_item = 100,               /* yield_item  */
  YYSYMBOL_semicolon_opt = 101,            /* semicolon_opt  */
  YYSYMBOL_all_or_distinct = 102,          /* all_or_distinct  */
  YYSYMBOL_single_query = 103,             /* single_query  */
  YYSYMBOL_query_part_init = 104,          /* query_part_init  */
  YYSYMBOL_query_part_last = 105,          /* query_part_last  */
  YYSYMBOL_reading_clause_list = 106,      /* reading_clause_list  */
  YYSYMBOL_reading_clause = 107,           /* reading_clause  */
  YYSYMBOL_updating_clause_list_0 = 108,   /* updating_clause_list_0  */
  YYSYMBOL_updating_clause_list_1 = 109,   /* updating_clause_list_1  */
  YYSYMBOL_updating_clause = 110,          /* updating_clause  */
  YYSYMBOL_subquery_stmt = 111,            /* subquery_stmt  */
  YYSYMBOL_subquery_stmt_with_return = 112, /* subquery_stmt_with_return  */
  YYSYMBOL_subquery_stmt_no_return = 113,  /* subquery_stmt_no_return  */
  YYSYMBOL_single_subquery = 114,          /* single_subquery  */
  YYSYMBOL_single_subquery_no_return = 115, /* single_subquery_no_return  */
  YYSYMBOL_subquery_part_init = 116,       /* subquery_part_init  */
  YYSYMBOL_cypher_varlen_opt = 117,        /* cypher_varlen_opt  */
  YYSYMBOL_cypher_range_opt = 118,         /* cypher_range_opt  */
  YYSYMBOL_cypher_range_idx = 119,         /* cypher_range_idx  */
  YYSYMBOL_cypher_range_idx_opt = 120,     /* cypher_range_idx_opt  */
  YYSYMBOL_Iconst = 121,                   /* Iconst  */
  YYSYMBOL_return = 122,                   /* return  */
  YYSYMBOL_return_item_list = 123,         /* return_item_list  */
  YYSYMBOL_return_item = 124,              /* return_item  */
  YYSYMBOL_order_by_opt = 125,             /* order_by_opt  */
  YYSYMBOL_sort_item_list = 126,           /* sort_item_list  */
  YYSYMBOL_sort_item = 127,                /* sort_item  */
  YYSYMBOL_order_opt = 128,                /* order_opt  */
  YYSYMBOL_skip_opt = 129,                 /* skip_opt  */
  YYSYMBOL_limit_opt = 130,                /* limit_opt  */
  YYSYMBOL_with = 131,                     /* with  */
  YYSYMBOL_match = 132,                    /* match  */
  YYSYMBOL_optional_opt = 133,             /* optional_opt  */
  YYSYMBOL_unwind = 134,                   /* unwind  */
  YYSYMBOL_create = 135,                   /* create  */
  YYSYMBOL_set = 136,                      /* set  */
  YYSYMBOL_set_item_list = 137,            /* set_item_list  */
  YYSYMBOL_set_item = 138,                 /* set_item  */
  YYSYMBOL_remove = 139,                   /* remove  */
  YYSYMBOL_remove_item_list = 140,         /* remove_item_list  */
  YYSYMBOL_remove_item = 141,              /* remove_item  */
  YYSYMBOL_delete = 142,                   /* delete  */
  YYSYMBOL_detach_opt = 143,               /* detach_opt  */
  YYSYMBOL_merge = 144,                    /* merge  */
  YYSYMBOL_merge_actions_opt = 145,        /* merge_actions_opt  */
  YYSYMBOL_merge_actions = 146,            /* merge_actions  */
  YYSYMBOL_merge_action = 147,             /* merge_action  */
  YYSYMBOL_where_opt = 148,                /* where_opt  */
  YYSYMBOL_utility_option_list = 149,      /* utility_option_list  */
  YYSYMBOL_utility_option_elem = 150,      /* utility_option_elem  */
  YYSYMBOL_utility_option_name = 151,      /* utility_option_name  */
  YYSYMBOL_utility_option_arg = 152,       /* utility_option_arg  */
  YYSYMBOL_pattern = 153,                  /* pattern  */
  YYSYMBOL_path = 154,                     /* path  */
  YYSYMBOL_anonymous_path = 155,           /* anonymous_path  */
  YYSYMBOL_simple_path_opt_parens = 156,   /* simple_path_opt_parens  */
  YYSYMBOL_simple_path = 157,              /* simple_path  */
  YYSYMBOL_path_node = 158,                /* path_node  */
  YYSYMBOL_path_relationship = 159,        /* path_relationship  */
  YYSYMBOL_path_relationship_body = 160,   /* path_relationship_body  */
  YYSYMBOL_label_opt = 161,                /* label_opt  */
  YYSYMBOL_properties_opt = 162,           /* properties_opt  */
  YYSYMBOL_expr = 163,                     /* expr  */
  YYSYMBOL_expr_opt = 164,                 /* expr_opt  */
  YYSYMBOL_expr_list = 165,                /* expr_list  */
  YYSYMBOL_expr_list_opt = 166,            /* expr_list_opt  */
  YYSYMBOL_expr_func = 167,                /* expr_func  */
  YYSYMBOL_expr_func_norm = 168,           /* expr_func_norm  */
  YYSYMBOL_expr_func_subexpr = 169,        /* expr_func_subexpr  */
  YYSYMBOL_expr_subquery = 170,            /* expr_subquery  */
  YYSYMBOL_subquery_pattern = 171,         /* subquery_pattern  */
  YYSYMBOL_property_value = 172,           /* property_value  */
  YYSYMBOL_expr_atom = 173,                /* expr_atom  */
  YYSYMBOL_expr_literal = 174,             /* expr_literal  */
  YYSYMBOL_map = 175,                      /* map  */
  YYSYMBOL_map_keyval_list_opt = 176,      /* map_keyval_list_opt  */
  YYSYMBOL_map_keyval_list = 177,          /* map_keyval_list  */
  YYSYMBOL_map_projection = 178,           /* map_projection  */
  YYSYMBOL_map_projection_elem_list = 179, /* map_projection_elem_list  */
  YYSYMBOL_map_projection_elem = 180,      /* map_projection_elem  */
  YYSYMBOL_list = 181,                     /* list  */
  YYSYMBOL_list_comprehension = 182,       /* list_comprehension  */
  YYSYMBOL_expr_case = 183,                /* expr_case  */
  YYSYMBOL_expr_case_when_list = 184,      /* expr_case_when_list  */
  YYSYMBOL_expr_case_when = 185,           /* expr_case_when  */
  YYSYMBOL_expr_case_default = 186,        /* expr_case_default  */
  YYSYMBOL_expr_var = 187,                 /* expr_var  */
  YYSYMBOL_func_name = 188,                /* func_name  */
  YYSYMBOL_property_key_name = 189,        /* property_key_name  */
  YYSYMBOL_var_name = 190,                 /* var_name  */
  YYSYMBOL_var_name_alias = 191,           /* var_name_alias  */
  YYSYMBOL_var_name_opt = 192,             /* var_name_opt  */
  YYSYMBOL_label_name = 193,               /* label_name  */
  YYSYMBOL_type_name = 194,                /* type_name  */
  YYSYMBOL_symbolic_name = 195,            /* symbolic_name  */
  YYSYMBOL_schema_name = 196,              /* schema_name  */
  YYSYMBOL_reserved_keyword = 197,         /* reserved_keyword  */
  YYSYMBOL_generic_type = 198,             /* generic_type  */
  YYSYMBOL_opt_type_modifiers = 199,       /* opt_type_modifiers  */
  YYSYMBOL_any_operator = 200,             /* any_operator  */
  YYSYMBOL_all_op = 201,                   /* all_op  */
  YYSYMBOL_math_op = 202,                  /* math_op  */
  YYSYMBOL_qual_op = 203,                  /* qual_op  */
  YYSYMBOL_safe_keywords = 204,            /* safe_keywords  */
  YYSYMBOL_conflicted_keywords = 205       /* conflicted_keywords  */
};
typedef enum yysymbol_kind_t yysymbol_kind_t;


/* Default (constant) value used for initialization for null
   right-hand sides.  Unlike the standard yacc.c template, here we set
   the default value of $$ to a zeroed-out value.  Since the default
   value is undefined, this behavior is technically correct.  */
static YYSTYPE yyval_default;
static YYLTYPE yyloc_default
# if defined YYLTYPE_IS_TRIVIAL && YYLTYPE_IS_TRIVIAL
  = { 1, 1, 1, 1 }
# endif
;

/* Second part of user prologue.  */
#line 254 "src/backend/cypher_gram.y"


/* internal alias check */
static bool has_internal_default_prefix(char *str);

/* unique name generation */
#define UNIQUE_NAME_NULL_PREFIX AGE_DEFAULT_PREFIX"unique_null_prefix"
static char *create_unique_name(char *prefix_name);
static unsigned long get_a_unique_number(void);

/* logical operators */
static Node *make_or_expr(Node *lexpr, Node *rexpr, int location);
static Node *make_and_expr(Node *lexpr, Node *rexpr, int location);
static Node *make_xor_expr(Node *lexpr, Node *rexpr, int location);
static Node *make_not_expr(Node *expr, int location);
static Node *make_comparison_and_expr(Node *lexpr, Node *rexpr, int location);
static Node *make_cypher_comparison_aexpr(A_Expr_Kind kind, char *name,
                                          Node *lexpr, Node *rexpr,
                                          int location);
static Node *make_cypher_comparison_boolexpr(BoolExprType boolop, List *args,
                                               int location);

/* arithmetic operators */
static Node *do_negate(Node *n, int location);
static void do_negate_float(Float *v);

/* indirection */
static Node *append_indirection(Node *expr, Node *selector);

/* literals */
static Node *make_int_const(int i, int location);
static Node *make_float_const(char *s, int location);
static Node *make_string_const(char *s, int location);
static Node *make_bool_const(bool b, int location);
static Node *make_null_const(int location);

/* typecast */
static Node *make_typecast_expr(Node *expr, Node *typname, int location);

/* functions */
static Node *make_function_expr(List *func_name, List *exprs, int location);
static Node *make_star_function_expr(List *func_name, List *exprs, int location);
static Node *make_distinct_function_expr(List *func_name, List *exprs, int location);
static FuncCall *node_to_agtype(Node* fnode, char *type, int location);

/* setops */
static Node *make_set_op(SetOperation op, bool all_or_distinct, List *larg,
                         List *rarg);
static Node *make_subquery_returnless_set_op(SetOperation op,
                                             bool all_or_distinct,
                                             List *larg,
                                             List *rarg);

/* VLE */
static cypher_relationship *build_VLE_relation(List *left_arg,
                                               cypher_relationship *cr,
                                               Node *right_arg,
                                               int left_arg_location,
                                               int cr_location);
/* comparison */
static bool is_A_Expr_a_comparison_operation(cypher_comparison_aexpr *a);
static Node *build_comparison_expression(Node *left_grammar_node,
                                         Node *right_grammar_node,
                                         char *opr_name, int location);

/* shared helper for list iteration constructs */
static char *extract_iter_variable_name(Node *var);

/* list_comprehension */
static Node *build_list_comprehension_node(Node *var, Node *expr,
                                           Node *where, Node *mapping_expr,
                                           int location);

/* predicate functions: all(), any(), none(), single() */
static Node *build_predicate_function_node(cypher_predicate_function_kind kind,
                                           Node *var, Node *expr,
                                           Node *where, int location);

/* pattern expression helper */
static Node *make_exists_pattern_sublink(Node *pattern, int location);

/* reduce(acc = init, var IN list | body) */
static Node *build_reduce_node(char *acc_varname, Node *init_expr,
                               char *elem_varname, Node *list_expr,
                               Node *body_expr, int location);

/* helper functions */
static ExplainStmt *make_explain_stmt(List *options);
static void validate_return_item_aliases(List *items, ag_scanner_t scanner);
static cypher_return *make_default_return_node(int location);


#line 454 "src/backend/cypher_gram.c"


#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef short
# undef short
#endif

/* On compilers that do not define __PTRDIFF_MAX__ etc., make sure
   <limits.h> and (if available) <stdint.h> are included
   so that the code can choose integer types of a good width.  */

#ifndef __PTRDIFF_MAX__
# include <limits.h> /* INFRINGES ON USER NAME SPACE */
# if defined __STDC_VERSION__ && 199901 <= __STDC_VERSION__
#  include <stdint.h> /* INFRINGES ON USER NAME SPACE */
#  define YY_STDINT_H
# endif
#endif

/* Narrow types that promote to a signed type and that can represent a
   signed or unsigned integer of at least N bits.  In tables they can
   save space and decrease cache pressure.  Promoting to a signed type
   helps avoid bugs in integer arithmetic.  */

#ifdef __INT_LEAST8_MAX__
typedef __INT_LEAST8_TYPE__ yytype_int8;
#elif defined YY_STDINT_H
typedef int_least8_t yytype_int8;
#else
typedef signed char yytype_int8;
#endif

#ifdef __INT_LEAST16_MAX__
typedef __INT_LEAST16_TYPE__ yytype_int16;
#elif defined YY_STDINT_H
typedef int_least16_t yytype_int16;
#else
typedef short yytype_int16;
#endif

/* Work around bug in HP-UX 11.23, which defines these macros
   incorrectly for preprocessor constants.  This workaround can likely
   be removed in 2023, as HPE has promised support for HP-UX 11.23
   (aka HP-UX 11i v2) only through the end of 2022; see Table 2 of
   <https://h20195.www2.hpe.com/V2/getpdf.aspx/4AA4-7673ENW.pdf>.  */
#ifdef __hpux
# undef UINT_LEAST8_MAX
# undef UINT_LEAST16_MAX
# define UINT_LEAST8_MAX 255
# define UINT_LEAST16_MAX 65535
#endif

#if defined __UINT_LEAST8_MAX__ && __UINT_LEAST8_MAX__ <= __INT_MAX__
typedef __UINT_LEAST8_TYPE__ yytype_uint8;
#elif (!defined __UINT_LEAST8_MAX__ && defined YY_STDINT_H \
       && UINT_LEAST8_MAX <= INT_MAX)
typedef uint_least8_t yytype_uint8;
#elif !defined __UINT_LEAST8_MAX__ && UCHAR_MAX <= INT_MAX
typedef unsigned char yytype_uint8;
#else
typedef short yytype_uint8;
#endif

#if defined __UINT_LEAST16_MAX__ && __UINT_LEAST16_MAX__ <= __INT_MAX__
typedef __UINT_LEAST16_TYPE__ yytype_uint16;
#elif (!defined __UINT_LEAST16_MAX__ && defined YY_STDINT_H \
       && UINT_LEAST16_MAX <= INT_MAX)
typedef uint_least16_t yytype_uint16;
#elif !defined __UINT_LEAST16_MAX__ && USHRT_MAX <= INT_MAX
typedef unsigned short yytype_uint16;
#else
typedef int yytype_uint16;
#endif
#ifndef YYPTRDIFF_T
# if defined __PTRDIFF_TYPE__ && defined __PTRDIFF_MAX__
#  define YYPTRDIFF_T __PTRDIFF_TYPE__
#  define YYPTRDIFF_MAXIMUM __PTRDIFF_MAX__
# elif defined PTRDIFF_MAX
#  ifndef ptrdiff_t
#   include <stddef.h> /* INFRINGES ON USER NAME SPACE */
#  endif
#  define YYPTRDIFF_T ptrdiff_t
#  define YYPTRDIFF_MAXIMUM PTRDIFF_MAX
# else
#  define YYPTRDIFF_T long
#  define YYPTRDIFF_MAXIMUM LONG_MAX
# endif
#endif

#ifndef YYSIZE_T
# ifdef __SIZE_TYPE__
#  define YYSIZE_T __SIZE_TYPE__
# elif defined size_t
#  define YYSIZE_T size_t
# elif defined __STDC_VERSION__ && 199901 <= __STDC_VERSION__
#  include <stddef.h> /* INFRINGES ON USER NAME SPACE */
#  define YYSIZE_T size_t
# else
#  define YYSIZE_T unsigned
# endif
#endif

#define YYSIZE_MAXIMUM                                  \
  YY_CAST (YYPTRDIFF_T,                                 \
           (YYPTRDIFF_MAXIMUM < YY_CAST (YYSIZE_T, -1)  \
            ? YYPTRDIFF_MAXIMUM                         \
            : YY_CAST (YYSIZE_T, -1)))

#define YYSIZEOF(X) YY_CAST (YYPTRDIFF_T, sizeof (X))


#ifndef YY_
# if defined YYENABLE_NLS && YYENABLE_NLS
#  if ENABLE_NLS
#   include <libintl.h> /* INFRINGES ON USER NAME SPACE */
#   define YY_(Msgid) dgettext ("bison-runtime", Msgid)
#  endif
# endif
# ifndef YY_
#  define YY_(Msgid) Msgid
# endif
#endif


#ifndef YYFREE
# define YYFREE free
#endif
#ifndef YYMALLOC
# define YYMALLOC malloc
#endif
#ifndef YYREALLOC
# define YYREALLOC realloc
#endif

#ifdef __cplusplus
  typedef bool yybool;
# define yytrue true
# define yyfalse false
#else
  /* When we move to stdbool, get rid of the various casts to yybool.  */
  typedef signed char yybool;
# define yytrue 1
# define yyfalse 0
#endif

#ifndef YYSETJMP
# include <setjmp.h>
# define YYJMP_BUF jmp_buf
# define YYSETJMP(Env) setjmp (Env)
/* Pacify Clang and ICC.  */
# define YYLONGJMP(Env, Val)                    \
 do {                                           \
   longjmp (Env, Val);                          \
   YY_ASSERT (0);                               \
 } while (yyfalse)
#endif

#ifndef YY_ATTRIBUTE_PURE
# if defined __GNUC__ && 2 < __GNUC__ + (96 <= __GNUC_MINOR__)
#  define YY_ATTRIBUTE_PURE __attribute__ ((__pure__))
# else
#  define YY_ATTRIBUTE_PURE
# endif
#endif

#ifndef YY_ATTRIBUTE_UNUSED
# if defined __GNUC__ && 2 < __GNUC__ + (7 <= __GNUC_MINOR__)
#  define YY_ATTRIBUTE_UNUSED __attribute__ ((__unused__))
# else
#  define YY_ATTRIBUTE_UNUSED
# endif
#endif

/* The _Noreturn keyword of C11.  */
#ifndef _Noreturn
# if (defined __cplusplus \
      && ((201103 <= __cplusplus && !(__GNUC__ == 4 && __GNUC_MINOR__ == 7)) \
          || (defined _MSC_VER && 1900 <= _MSC_VER)))
#  define _Noreturn [[noreturn]]
# elif ((!defined __cplusplus || defined __clang__) \
        && (201112 <= (defined __STDC_VERSION__ ? __STDC_VERSION__ : 0) \
            || (!defined __STRICT_ANSI__ \
                && (4 < __GNUC__ + (7 <= __GNUC_MINOR__) \
                    || (defined __apple_build_version__ \
                        ? 6000000 <= __apple_build_version__ \
                        : 3 < __clang_major__ + (5 <= __clang_minor__))))))
   /* _Noreturn works as-is.  */
# elif (2 < __GNUC__ + (8 <= __GNUC_MINOR__) || defined __clang__ \
        || 0x5110 <= __SUNPRO_C)
#  define _Noreturn __attribute__ ((__noreturn__))
# elif 1200 <= (defined _MSC_VER ? _MSC_VER : 0)
#  define _Noreturn __declspec (noreturn)
# else
#  define _Noreturn
# endif
#endif

/* Suppress unused-variable warnings by "using" E.  */
#if ! defined lint || defined __GNUC__
# define YY_USE(E) ((void) (E))
#else
# define YY_USE(E) /* empty */
#endif

/* Suppress an incorrect diagnostic about yylval being uninitialized.  */
#if defined __GNUC__ && ! defined __ICC && 406 <= __GNUC__ * 100 + __GNUC_MINOR__
# if __GNUC__ * 100 + __GNUC_MINOR__ < 407
#  define YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN                           \
    _Pragma ("GCC diagnostic push")                                     \
    _Pragma ("GCC diagnostic ignored \"-Wuninitialized\"")
# else
#  define YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN                           \
    _Pragma ("GCC diagnostic push")                                     \
    _Pragma ("GCC diagnostic ignored \"-Wuninitialized\"")              \
    _Pragma ("GCC diagnostic ignored \"-Wmaybe-uninitialized\"")
# endif
# define YY_IGNORE_MAYBE_UNINITIALIZED_END      \
    _Pragma ("GCC diagnostic pop")
#else
# define YY_INITIAL_VALUE(Value) Value
#endif
#ifndef YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
# define YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
# define YY_IGNORE_MAYBE_UNINITIALIZED_END
#endif
#ifndef YY_INITIAL_VALUE
# define YY_INITIAL_VALUE(Value) /* Nothing. */
#endif

#if defined __cplusplus && defined __GNUC__ && ! defined __ICC && 6 <= __GNUC__
# define YY_IGNORE_USELESS_CAST_BEGIN                          \
    _Pragma ("GCC diagnostic push")                            \
    _Pragma ("GCC diagnostic ignored \"-Wuseless-cast\"")
# define YY_IGNORE_USELESS_CAST_END            \
    _Pragma ("GCC diagnostic pop")
#endif
#ifndef YY_IGNORE_USELESS_CAST_BEGIN
# define YY_IGNORE_USELESS_CAST_BEGIN
# define YY_IGNORE_USELESS_CAST_END
#endif


#define YY_ASSERT(E) ((void) (0 && (E)))

/* YYFINAL -- State number of the termination state.  */
#define YYFINAL  10
/* YYLAST -- Last index in YYTABLE.  */
#define YYLAST   3433

/* YYNTOKENS -- Number of terminals.  */
#define YYNTOKENS  95
/* YYNNTS -- Number of nonterminals.  */
#define YYNNTS  111
/* YYNRULES -- Number of rules.  */
#define YYNRULES  336
/* YYNSTATES -- Number of states.  */
#define YYNSTATES  579
/* YYMAXRHS -- Maximum number of symbols on right-hand side of rule.  */
#define YYMAXRHS 12
/* YYMAXLEFT -- Maximum number of symbols to the left of a handle
   accessed by $0, $-1, etc., in any rule.  */
#define YYMAXLEFT 0

/* YYMAXUTOK -- Last valid token kind.  */
#define YYMAXUTOK   329

/* YYTRANSLATE(TOKEN-NUM) -- Symbol number corresponding to TOKEN-NUM
   as returned by yylex, with out-of-bounds checking.  */
#define YYTRANSLATE(YYX)                                \
  (0 <= (YYX) && (YYX) <= YYMAXUTOK                     \
   ? YY_CAST (yysymbol_kind_t, yytranslate[YYX])        \
   : YYSYMBOL_YYUNDEF)

/* YYTRANSLATE[TOKEN-NUM] -- Symbol number corresponding to TOKEN-NUM
   as returned by yylex.  */
static const yytype_int8 yytranslate[] =
{
       0,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,    79,     2,     2,
      85,    86,    77,    75,    89,    76,    87,    78,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,    91,    90,
      73,    72,    74,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,    83,     2,    84,    80,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,    93,    92,    94,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     1,     2,     3,     4,
       5,     6,     7,     8,     9,    10,    11,    12,    13,    14,
      15,    16,    17,    18,    19,    20,    21,    22,    23,    24,
      25,    26,    27,    28,    29,    30,    31,    32,    33,    34,
      35,    36,    37,    38,    39,    40,    41,    42,    43,    44,
      45,    46,    47,    48,    49,    50,    51,    52,    53,    54,
      55,    56,    57,    58,    59,    60,    61,    62,    63,    64,
      65,    66,    67,    68,    69,    70,    71,    81,    82,    88
};

#if YYDEBUG
/* YYRLINE[YYN] -- source line where rule number YYN was defined.  */
static const yytype_int16 yyrline[] =
{
       0,   353,   353,   376,   385,   395,   405,   414,   426,   430,
     437,   444,   474,   482,   517,   521,   528,   540,   554,   556,
     560,   564,   569,   580,   588,   591,   598,   602,   606,   614,
     617,   624,   625,   626,   631,   634,   638,   642,   649,   650,
     651,   652,   653,   657,   661,   668,   672,   679,   683,   690,
     697,   708,   719,   722,   729,   749,   755,   764,   774,   780,
     787,   788,   791,   798,   811,   828,   832,   839,   851,   863,
     884,   887,   894,   898,   905,   922,   925,   929,   933,   937,
     945,   948,   956,   959,   966,   983,  1007,  1021,  1026,  1033,
    1053,  1069,  1083,  1087,  1094,  1106,  1121,  1135,  1139,  1146,
    1164,  1178,  1183,  1192,  1207,  1211,  1218,  1222,  1246,  1251,
    1264,  1267,  1274,  1278,  1285,  1292,  1298,  1309,  1315,  1319,
    1323,  1328,  1339,  1343,  1351,  1352,  1367,  1382,  1383,  1390,
    1394,  1402,  1417,  1435,  1444,  1453,  1465,  1480,  1497,  1515,
    1518,  1526,  1529,  1530,  1548,  1552,  1556,  1560,  1564,  1568,
    1572,  1576,  1580,  1584,  1588,  1592,  1596,  1600,  1604,  1608,
    1612,  1616,  1620,  1624,  1635,  1646,  1650,  1662,  1674,  1686,
    1697,  1715,  1820,  1824,  1828,  1833,  1836,  1840,  1844,  1852,
    1855,  1859,  1860,  1864,  1868,  1873,  1888,  1896,  1905,  1909,
    1918,  1922,  1926,  1932,  1938,  1942,  1946,  1950,  1954,  1961,
    1980,  2016,  2029,  2036,  2037,  2047,  2058,  2069,  2070,  2071,
    2072,  2076,  2080,  2084,  2088,  2092,  2096,  2100,  2101,  2102,
    2103,  2107,  2130,  2133,  2137,  2141,  2148,  2162,  2166,  2173,
    2185,  2197,  2209,  2224,  2241,  2254,  2258,  2262,  2269,  2281,
    2295,  2299,  2306,  2319,  2324,  2330,  2346,  2356,  2363,  2367,
    2404,  2405,  2416,  2420,  2424,  2428,  2432,  2436,  2437,  2445,
    2446,  2453,  2466,  2471,  2480,  2484,  2488,  2495,  2496,  2500,
    2501,  2502,  2503,  2504,  2505,  2506,  2507,  2508,  2509,  2510,
    2511,  2515,  2519,  2531,  2532,  2533,  2534,  2535,  2536,  2537,
    2538,  2539,  2540,  2541,  2542,  2543,  2544,  2545,  2546,  2547,
    2548,  2549,  2550,  2551,  2552,  2553,  2554,  2555,  2556,  2557,
    2558,  2559,  2560,  2561,  2562,  2563,  2564,  2565,  2566,  2567,
    2568,  2569,  2570,  2571,  2572,  2573,  2574,  2575,  2576,  2577,
    2578,  2579,  2580,  2584,  2585,  2586,  2587
};
#endif

#define YYPACT_NINF (-440)
#define YYTABLE_NINF (-266)

/* YYPACT[STATE-NUM] -- Index in YYTABLE of the portion describing
   STATE-NUM.  */
static const yytype_int16 yypact[] =
{
      46,    15,   103,   -20,  -440,  -440,    57,  -440,  3305,   -20,
    -440,    24,  -440,  -440,  -440,   575,  -440,   -20,   -20,  -440,
    -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,
    -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,
    -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,
    -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,
    -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,
      98,  -440,   191,  -440,  -440,  -440,  -440,  -440,  3362,    22,
    -440,    22,  -440,  1282,  1282,  1282,    31,  -440,    -1,   687,
    -440,  -440,     1,  -440,  -440,  -440,  -440,  -440,   117,  -440,
     -20,  -440,  -440,  -440,  3305,  -440,  -440,  -440,  -440,  -440,
    -440,  -440,    87,    76,    97,  -440,   107,   136,    26,   153,
    -440,  -440,  -440,   126,  -440,   172,  -440,   175,  -440,  -440,
    -440,  -440,  -440,   160,   161,  1365,   163,   -14,    50,  -440,
     164,  1282,  -440,   167,   173,   174,  -440,  1282,  1282,  1448,
    3246,   171,  -440,  -440,  2639,  -440,  -440,  -440,  -440,  -440,
    -440,  -440,  -440,  -440,  -440,  -440,   168,  1282,   178,  -440,
    1705,  1748,   950,  1033,  -440,  -440,  -440,    22,  1282,  -440,
     -20,  -440,  1282,  3362,   780,   263,   263,     2,  -440,   181,
      22,   188,   192,   195,   200,    17,  -440,   175,  -440,  1282,
    1282,  1282,  1791,    -7,  -440,  1282,   865,   200,    22,   200,
    1282,  2983,  3105,   263,  1282,   336,  2682,   187,   203,     7,
    1834,    56,  -440,  -440,  -440,  -440,   194,   202,   207,  -440,
    -440,  -440,  -440,  -440,  1282,  1282,  1282,  1282,  3246,  1282,
    1282,   230,  1282,    28,   167,  1282,   233,  1282,  1282,  1282,
    1282,  1282,  1116,  1282,  1282,  1282,  1282,  1282,  1282,  1282,
    1526,   269,  1282,  1282,  1282,  3362,  1199,  -440,   -32,  -440,
    1913,  1199,   -32,   -34,  2639,   187,  -440,   -28,  -440,  1956,
     234,  -440,  1282,   220,  -440,   114,  -440,  -440,  3246,    20,
    -440,   192,   263,   228,  -440,  -440,   251,   252,  -440,  2725,
    2768,  1999,  1282,    -7,  1282,  -440,   277,   115,  1282,   229,
    -440,   125,   222,   253,   257,  -440,  -440,  -440,   256,  -440,
     239,   241,   245,   240,  2811,  -440,  -440,  -440,  -440,  -440,
    -440,  -440,  -440,  -440,  -440,  -440,  -440,  -440,   242,   246,
     267,  -440,  -440,   271,  2854,  1282,  1282,  -440,  -440,  -440,
    3246,  1282,  -440,  3026,  3026,  3026,   259,  -440,  -440,  2940,
     384,  1282,   688,   305,  -440,  2897,  1282,  2983,  3026,  3026,
    3026,  1609,  1282,  1609,    11,    11,    11,   694,  2072,   345,
     347,   269,  3180,   -44,  -440,  -440,   272,   274,  -440,  2639,
    2115,  -440,  -440,  -440,   -32,   342,  1199,   307,  3362,   -32,
     307,  1282,  -440,  1282,  -440,  3362,  1282,   129,  -440,  -440,
    -440,  -440,  -440,    12,   282,  -440,   293,   181,   296,  1282,
    1282,  1282,  1282,  1282,   338,  2639,  -440,  -440,   141,  -440,
    -440,  -440,    24,    24,   545,  -440,  -440,  -440,  3246,  -440,
    1282,  3105,  -440,  1282,  1282,   258,  2639,   285,  2639,  1282,
    -440,   384,  -440,   384,   347,  -440,  1282,  -440,  -440,  1526,
    -440,  1282,   307,  1282,  -440,  1282,   333,  -440,   307,   333,
    2639,  -440,  -440,   -28,  -440,   297,  -440,  -440,   302,  -440,
     178,   178,   170,   343,  2639,  -440,  -440,  -440,   200,  -440,
    -440,  -440,  -440,   440,  -440,  1589,   607,  1282,  -440,  1282,
    1282,   148,  2639,   300,  -440,  2639,   333,   303,  -440,  1662,
    2639,  1282,  -440,   333,   256,  -440,  -440,    82,    36,  1282,
    1282,  -440,  -440,  -440,  -440,  1282,   263,  1282,   461,  2158,
    2639,  -440,  -440,  -440,  1282,  -440,  -440,  -440,  -440,  -440,
    2639,   256,  -440,  -440,  -440,   377,   380,  -440,    12,   311,
    2201,  2280,   225,   559,  2359,   354,  2438,  -440,  1282,  -440,
    -440,  -440,   395,   316,  -440,  -440,  -440,  -440,  1282,  -440,
    2517,  -440,  -440,  -440,   604,  -440,  1282,  2560,  -440
};

/* YYDEFACT[STATE-NUM] -- Default reduction number in state STATE-NUM.
   Performed when YYTABLE does not specify something else to do.  Zero
   means the default is an error.  */
static const yytype_int16 yydefact[] =
{
      24,    24,     0,    18,     8,    29,    24,    24,     0,    18,
       1,    22,    19,     2,    23,    34,    24,    18,    18,   115,
     283,   284,   285,   286,   287,   288,   289,   290,   291,   292,
     293,   294,   295,   296,   297,   298,   299,   300,   301,   302,
     303,   304,   305,   306,   307,   308,   309,   310,   311,   312,
     313,   314,   315,   316,   317,   318,   319,   320,   321,   322,
     323,   324,   325,   326,   328,   327,   329,   330,   331,   332,
       0,   112,   121,   116,     3,    20,    21,    24,     0,     0,
     101,     0,    87,     0,     0,     0,    33,    30,     0,    26,
      36,    31,     0,    32,    38,    39,    40,    41,     0,    42,
      18,     5,     4,    24,     0,   118,   117,   120,   119,   114,
       9,   256,    10,     0,     0,   245,   249,     0,   252,    90,
     122,   124,   126,   127,   129,     0,   249,   104,   211,   212,
     213,   204,   281,   283,   286,   292,   293,   295,   304,   215,
     311,   312,   216,   314,   318,   322,   214,     0,   179,   252,
     222,    96,    97,   206,    99,   209,   181,   182,   210,   174,
     203,   217,   218,   219,   220,   207,   208,     0,    91,    92,
       0,     0,     0,     0,    27,    25,    37,     0,     0,     6,
      18,   113,     0,     0,     0,     0,   252,     0,   253,   139,
       0,     0,   138,     0,     0,     0,   103,   105,   106,     0,
       0,   327,     0,   244,   240,     0,     0,    52,     0,    52,
       0,   147,     0,     0,     0,   165,   177,   180,     0,   127,
       0,   245,   333,   334,   335,   336,     0,   223,     0,   257,
     248,   258,   259,   260,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,   175,     0,     0,
       0,   155,     0,     0,     0,     0,   301,    69,    70,    65,
      68,   301,    70,   110,   177,   100,     7,   110,    14,    17,
      11,   246,   301,     0,   183,     0,   247,   128,     0,   141,
     123,   138,   252,     0,   130,   125,     0,     0,   107,     0,
       0,     0,     0,   244,     0,   241,     0,     0,   301,     0,
     190,     0,     0,    43,    44,    45,    47,    29,   110,    51,
       0,     0,     0,     0,     0,   267,   280,   278,   279,   277,
     275,   276,   269,   270,   271,   272,   273,   274,   257,     0,
       0,   264,   268,     0,     0,     0,     0,   233,   205,   221,
       0,     0,    98,   149,   151,   153,   263,   255,   173,   145,
     168,     0,   162,     0,   163,   144,     0,   146,   148,   150,
     152,   156,     0,   157,   158,   159,   160,   161,   176,     0,
     171,   154,     0,     0,   227,   230,     0,   249,    93,    95,
      94,   250,    89,   251,    70,     0,     0,    80,     0,    70,
      80,     0,    86,     0,    12,     0,     0,     0,   185,   184,
     140,   254,   143,   141,     0,   142,     0,   139,   133,     0,
       0,     0,     0,     0,     0,   243,   239,   187,     0,   193,
     191,   200,    22,    22,    50,   201,   188,   189,     0,   199,
       0,     0,   282,     0,     0,   162,   178,     0,   224,     0,
     261,   167,   164,   166,   172,   169,   175,   232,   229,     0,
     226,     0,    80,     0,    66,     0,    82,    67,    80,    82,
     111,    15,    16,   110,   186,     0,   131,   135,    55,   134,
     109,   108,   162,   162,   242,   238,   192,    52,    52,    33,
      49,    53,   202,   162,   266,     0,   162,     0,   234,     0,
       0,     0,   176,     0,   228,   231,    82,    71,    72,    75,
      81,     0,    64,    82,   110,    13,   132,    58,   141,     0,
       0,    46,    29,    48,    29,     0,     0,     0,     0,     0,
     225,   262,   170,    63,     0,    76,    77,    78,    79,    74,
      83,   110,    85,    62,    54,    56,     0,    59,   141,     0,
       0,     0,    88,    50,     0,     0,     0,   235,     0,   236,
      73,    84,    61,     0,   136,   194,   195,   196,     0,   197,
       0,    60,    57,   137,     0,   237,     0,     0,   198
};

/* YYPGOTO[NTERM-NUM].  */
static const yytype_int16 yypgoto[] =
{
    -440,  -440,   189,   386,    -4,     3,     6,  -255,  -440,  -440,
    -440,  -300,  -440,  -440,  -440,   318,   196,   -79,   -73,  -440,
    -440,  -278,  -440,  -440,  -153,  -144,  -440,   339,  -125,    25,
    -254,  -440,  -110,  -440,  -318,  -439,   344,  -440,  -440,  -440,
    -440,  -440,  -184,   169,  -440,  -440,   201,  -440,  -440,  -440,
    -440,  -440,   243,  -267,  -440,   335,  -440,  -440,   270,   -65,
     -75,  -440,   -80,   260,  -440,   158,    35,  -388,   -83,    -2,
    -170,  -440,  -440,   -57,  -440,  -440,  -440,  -440,  -440,  -440,
    -277,  -440,  -440,  -440,  -440,    -3,  -440,  -440,  -440,   255,
    -183,   155,   -69,  -440,  -143,   -76,  -301,   177,  -440,  -440,
      43,  -201,  -440,  -440,  -440,    18,  -440,  -440,   218,     5,
    -440
};

/* YYDEFGOTO[NTERM-NUM].  */
static const yytype_int16 yydefgoto[] =
{
       0,     2,     3,   489,   277,   278,    13,    77,     4,     5,
      14,    15,    87,    88,    89,    90,   312,   313,   314,   315,
     316,   317,   518,   544,   545,   546,   547,   490,   268,   269,
     397,   507,   508,   539,   466,   512,   491,    91,    92,    93,
      94,    95,   168,   169,    96,   151,   152,    97,    98,    99,
     196,   197,   198,   402,    70,    71,    72,   109,   119,   120,
     153,   122,   123,   124,   193,   293,   289,   414,   274,   379,
     217,   218,   155,   156,   157,   158,   319,   321,   159,   160,
     161,   226,   227,   162,   383,   384,   163,   164,   165,   203,
     204,   306,   166,   114,   386,   115,   392,   189,   410,   356,
     116,   230,   231,   358,   450,   340,   341,   342,   167,   117,
     233
};

/* YYTABLE[YYPACT[STATE-NUM]] -- What to do in state STATE-NUM.  If
   positive, shift that token.  If negative, reduce the rule whose
   number is the opposite.  If YYTABLE_NINF, syntax error.  */
static const yytype_int16 yytable[] =
{
     154,   170,   171,   125,   121,   125,   121,   228,   275,   113,
     404,   339,   415,    73,   285,    74,   127,   434,   400,   412,
     305,   112,   395,   101,   102,   475,   238,   412,   111,   304,
     514,   -28,   111,     6,   401,   307,   311,   357,   187,   240,
     401,    75,   188,   412,    11,   459,   177,   296,   272,   241,
     460,   435,   202,   242,   243,   190,   172,   396,   211,    76,
     302,   403,   297,  -253,   215,   216,   220,   533,   173,   219,
      12,   206,   246,   221,   541,   191,   363,   364,   192,   207,
     191,     7,   469,   192,   261,   543,     1,   411,   287,   270,
     270,   256,   413,   287,   257,   -28,   -61,   467,   258,   279,
       8,   125,   121,    10,   472,   150,   179,   118,   548,    73,
     188,   186,   407,   150,   125,   121,   299,   300,   301,   295,
     305,   -28,   126,    16,   126,   290,   280,   324,  -245,   150,
     549,   344,   318,   320,   318,   208,   415,   343,   428,   322,
     462,   394,  -245,   209,   506,   468,   399,  -253,   178,  -245,
     513,   154,   353,   354,   355,   232,   359,   360,   182,   362,
     563,   126,   365,   183,   367,   368,   369,   370,   371,   373,
     374,   375,   376,   377,   378,   380,   381,   487,   488,   170,
     389,   390,   184,   270,   103,   238,   276,   104,   270,   391,
       9,   385,  -246,   229,   105,    17,    18,   106,   240,   191,
     409,   427,   192,   346,   346,   100,   515,   447,   241,   522,
     524,   430,  -266,  -266,   346,   474,   188,   232,   346,   301,
     126,   425,   552,   185,   553,   195,   281,   486,   286,   126,
     346,   246,   107,   126,   531,   480,   481,   346,   519,   458,
     339,   415,   190,   232,   194,   199,   200,   542,   205,   210,
      78,   126,   212,   257,   108,   338,   126,   258,   213,   214,
     234,   260,   445,   446,   291,   232,   110,   262,   448,   111,
     393,   415,   288,   238,   561,   292,   346,    82,   451,   501,
     186,   229,   172,   453,   238,   118,   240,   347,   349,   454,
      85,   350,   180,   232,   173,   492,   241,   240,   351,   361,
    -266,  -266,   366,   387,   418,   406,   408,   241,   126,   419,
     420,   242,   243,   270,   426,   429,   431,   432,   470,   246,
     279,   433,   391,   279,   401,   436,   497,   437,  -265,   391,
     246,   229,   438,   441,   439,   126,   170,   170,   482,   483,
     484,   257,   498,   443,   449,   258,   253,   254,   255,   256,
     499,   238,   257,   442,   452,   232,   258,   493,   238,   456,
     495,   496,   238,   461,   240,  -257,   463,   465,   476,   477,
     479,   240,   259,   502,   241,   485,   500,   511,   505,   517,
     509,   241,   510,   516,   532,  -266,  -266,   232,   259,   259,
     385,   -60,   534,   229,   562,   564,   568,   246,   543,   238,
     573,    86,   473,   393,   246,   323,   471,   176,   521,   571,
     393,   520,  -266,   318,   528,   523,   529,   530,   572,   257,
     259,   464,  -266,   258,   560,   229,   257,   174,   540,   259,
     258,   388,   175,   259,   259,   352,   550,   551,   259,   181,
     298,   126,   554,   232,   556,  -266,   232,   273,   126,   416,
     555,   509,   478,   294,   503,   238,   504,   303,   424,   494,
       0,     0,     0,     0,   232,     0,     0,   257,   240,   417,
     132,   258,   235,   236,   237,   570,   238,     0,   241,   259,
     239,   229,  -266,  -266,   338,   574,     0,     0,   259,   240,
       0,     0,   259,   577,     0,     0,     0,   259,     0,   241,
       0,   246,   387,   242,   243,     0,     0,     0,   525,     0,
       0,     0,   244,     0,   245,     0,     0,   259,   259,   259,
       0,     0,   246,   257,     0,     0,     0,   258,     0,     0,
       0,   247,     0,   248,   249,   250,   251,   252,   253,   254,
     255,   256,   259,     0,   257,   557,     0,     0,   258,     0,
       0,     0,     0,   558,     0,     0,     0,     0,     0,     0,
       0,     0,   259,     0,     0,     0,     0,     0,     0,   126,
      78,   259,   259,   259,     0,     0,     0,   259,   259,     0,
     259,     0,     0,   259,    78,   259,   259,   259,   259,   259,
     -88,   259,   259,   259,   259,   259,   259,    82,   259,   259,
      78,     0,   172,     0,   -88,    79,  -102,   259,   259,    80,
      85,    82,     0,   132,   173,   235,   236,   237,     0,   238,
     -88,    81,   238,   239,    85,     0,     0,    82,   173,     0,
       0,    83,   240,    84,     0,   240,     0,     0,     0,     0,
      85,     0,   241,   259,     0,   241,   242,   243,     0,  -266,
    -266,     0,     0,     0,     0,   244,     0,   245,     0,     0,
       0,     0,     0,   259,   259,   246,   259,     0,   246,   259,
       0,   259,   259,     0,   247,   527,   248,   249,   250,   251,
     252,   253,   254,   255,   256,     0,     0,   257,   259,     0,
     257,   258,     0,     0,   258,     0,   576,     0,     0,     0,
     259,   259,   259,   238,     0,     0,     0,     0,     0,   238,
       0,   259,     0,   259,   259,     0,   240,    79,  -102,     0,
     259,    80,   240,   259,     0,     0,   241,   259,   259,     0,
    -266,  -266,   241,    81,     0,     0,   242,   243,     0,     0,
       0,     0,     0,    83,   -35,    84,   259,   259,   259,   246,
       0,     0,     0,     0,     0,   246,   -35,     0,   259,     0,
       0,     0,     0,     0,     0,     0,     0,     0,   259,   259,
       0,   257,   259,     0,   259,   258,     0,   257,     0,     0,
       0,   258,     0,   128,   129,   130,   111,   131,   259,   132,
       0,     0,   259,     0,     0,   259,     0,   133,    21,    22,
     134,    24,    25,    26,    27,    28,   135,   136,    31,   137,
      33,    34,    35,    36,    37,   282,    39,     0,    40,   138,
      42,   139,    43,    44,    45,    46,    47,   140,   141,   142,
      50,   143,    52,    53,    54,   144,    56,    57,    58,   145,
      60,    61,    62,   146,    63,     0,    64,    65,    66,    67,
      68,    69,     0,     0,     0,     0,   147,   283,     0,     0,
       0,     0,     0,   148,     0,   149,   284,     0,   128,   129,
     130,   111,   131,   150,   132,     0,     0,     0,     0,     0,
       0,     0,   133,    21,    22,   134,    24,    25,    26,    27,
      28,   135,   136,    31,   137,    33,    34,    35,    36,    37,
     308,    39,     0,    40,   138,    42,   139,    43,    44,    45,
      46,    47,   140,   141,   142,    50,   143,    52,    53,    54,
     144,    56,    57,    58,   145,    60,    61,    62,   146,    63,
       0,    64,    65,    66,    67,    68,    69,     0,     0,     0,
       0,   147,   309,     0,     0,     0,     0,     0,   148,     0,
     149,   310,     0,   128,   129,   130,   111,   131,   150,   132,
       0,     0,     0,     0,     0,     0,     0,   133,    21,    22,
     134,    24,    25,    26,    27,    28,   135,   136,    31,   137,
      33,    34,    35,    36,    37,   266,    39,     0,    40,   138,
      42,   139,    43,    44,    45,    46,    47,   140,   141,   142,
      50,   143,    52,    53,    54,   144,    56,    57,    58,   145,
      60,    61,    62,   146,    63,     0,    64,    65,    66,    67,
      68,    69,     0,     0,     0,     0,   147,   267,     0,     0,
       0,     0,     0,   148,     0,   149,   128,   129,   130,   111,
     131,     0,   132,   150,     0,     0,     0,     0,     0,     0,
     133,    21,    22,   134,    24,    25,    26,    27,    28,   135,
     136,    31,   137,    33,    34,    35,    36,    37,   271,    39,
       0,    40,   138,    42,   139,    43,    44,    45,    46,    47,
     140,   141,   142,    50,   143,    52,    53,    54,   144,    56,
      57,    58,   145,    60,    61,    62,   146,    63,     0,    64,
      65,    66,    67,    68,    69,     0,     0,     0,     0,   147,
     267,     0,     0,     0,     0,     0,   148,     0,   149,   128,
     129,   130,   111,   131,     0,   132,   150,     0,     0,     0,
       0,     0,     0,   133,    21,    22,   134,    24,    25,    26,
      27,    28,   135,   136,    31,   137,    33,    34,    35,    36,
      37,    38,    39,     0,    40,   138,    42,   139,    43,    44,
      45,    46,    47,   140,   141,   142,    50,   143,    52,    53,
      54,   144,    56,    57,    58,   145,    60,    61,    62,   146,
      63,     0,    64,    65,    66,    67,    68,    69,     0,     0,
     372,     0,   147,     0,     0,     0,     0,     0,     0,   148,
       0,   149,   128,   129,   130,   111,   131,     0,   132,   150,
       0,     0,     0,     0,     0,     0,   133,    21,    22,   134,
      24,    25,    26,    27,    28,   135,   136,    31,   137,    33,
      34,    35,    36,    37,    38,    39,     0,    40,   138,    42,
     139,    43,    44,    45,    46,    47,   140,   141,   142,    50,
     143,    52,    53,    54,   144,    56,    57,    58,   145,    60,
      61,    62,   146,    63,     0,    64,    65,    66,    67,    68,
      69,     0,     0,     0,     0,   147,   267,     0,     0,     0,
       0,     0,   148,     0,   149,   128,   129,   130,   111,   131,
       0,   132,   150,     0,     0,     0,     0,     0,     0,   133,
      21,    22,   134,    24,    25,    26,    27,    28,   135,   136,
      31,   137,    33,    34,    35,    36,    37,    38,    39,     0,
      40,   138,    42,   139,    43,    44,    45,    46,    47,   140,
     141,   142,    50,   143,    52,    53,    54,   144,    56,    57,
      58,   145,    60,    61,    62,   146,    63,     0,    64,    65,
      66,    67,    68,    69,     0,     0,     0,     0,   147,     0,
       0,     0,     0,     0,     0,   148,     0,   149,   128,   129,
     130,   111,   131,     0,   132,   150,     0,     0,     0,     0,
       0,     0,   133,    21,    22,   134,    24,    25,    26,    27,
      28,   135,   136,    31,   137,    33,    34,    35,    36,    37,
      38,    39,     0,    40,   138,    42,   139,    43,    44,    45,
      46,    47,   140,   141,   142,    50,   143,    52,    53,    54,
     144,    56,    57,    58,   145,    60,    61,    62,   146,    63,
       0,    64,   201,    66,    67,    68,    69,     0,     0,     0,
       0,   147,     0,     0,     0,     0,     0,     0,   148,     0,
     149,   128,   129,   130,   111,   131,     0,   132,   150,     0,
       0,     0,     0,     0,     0,   133,    21,    22,   134,    24,
      25,    26,    27,    28,   135,   136,    31,   137,    33,    34,
      35,    36,    37,    38,    39,     0,    40,   138,    42,   139,
      43,    44,    45,    46,    47,   140,   141,   142,    50,   143,
      52,    53,    54,   144,    56,    57,    58,   145,    60,    61,
      62,   146,    63,     0,    64,    65,    66,    67,    68,    69,
       0,     0,     0,     0,   147,     0,     0,     0,     0,     0,
       0,   148,   111,   149,     0,     0,     0,     0,     0,     0,
       0,   150,     0,    20,    21,    22,    23,    24,    25,    26,
      27,    28,    29,    30,    31,    32,    33,    34,    35,    36,
      37,    38,    39,   222,    40,    41,    42,   223,    43,    44,
      45,    46,    47,    48,    49,   224,    50,    51,    52,    53,
      54,    55,    56,    57,    58,    59,    60,    61,    62,   225,
      63,     0,    64,    65,    66,    67,    68,    69,   132,     0,
     235,   236,   237,     0,   238,     0,     0,     0,   239,     0,
       0,     0,     0,   382,     0,     0,     0,   240,   132,     0,
       0,     0,     0,     0,   238,     0,     0,   241,     0,     0,
       0,   242,   243,     0,     0,     0,     0,   240,     0,     0,
     244,     0,   245,     0,     0,     0,     0,   241,     0,     0,
     246,   242,   243,     0,     0,     0,     0,     0,     0,   247,
     244,   248,   249,   250,   251,   252,   253,   254,   255,   256,
     246,   132,   257,   235,   236,   237,   258,   238,   526,     0,
       0,   239,     0,     0,   535,   536,   253,   254,   255,   256,
     240,     0,   257,     0,   537,   538,   258,     0,     0,     0,
     241,     0,     0,     0,   242,   243,     0,     0,     0,     0,
       0,     0,     0,   244,   132,   245,   235,   236,   237,     0,
     238,   263,     0,   246,   239,     0,     0,     0,     0,     0,
       0,     0,   247,   240,   248,   249,   250,   251,   252,   253,
     254,   255,   256,   241,     0,   257,     0,   242,   243,   258,
       0,     0,     0,     0,     0,     0,   244,   132,   245,   235,
     236,   237,     0,   238,     0,     0,   246,   239,     0,   265,
       0,     0,     0,     0,     0,   247,   240,   264,   249,   250,
     251,   252,   253,   254,   255,   256,   241,     0,   257,     0,
     242,   243,   258,     0,     0,     0,     0,     0,     0,   244,
     132,   245,   235,   236,   237,     0,   238,     0,     0,   246,
     239,     0,     0,     0,     0,     0,     0,     0,   247,   240,
     248,   249,   250,   251,   252,   253,   254,   255,   256,   241,
       0,   257,     0,   242,   243,   258,     0,     0,     0,     0,
       0,     0,   244,   132,   245,   235,   236,   237,     0,   238,
       0,     0,   246,   239,     0,     0,     0,     0,   302,     0,
       0,   247,   240,   248,   249,   250,   251,   252,   253,   254,
     255,   256,   241,     0,   257,     0,   242,   243,   258,     0,
       0,     0,     0,     0,     0,   244,     0,   245,     0,     0,
       0,     0,     0,     0,     0,   246,     0,     0,     0,     0,
       0,     0,     0,     0,   247,     0,   248,   249,   250,   251,
     252,   253,   254,   255,   256,     0,     0,   257,     0,     0,
     348,   258,   132,     0,   235,   236,   237,     0,   238,     0,
       0,     0,   239,     0,   398,     0,     0,     0,     0,     0,
       0,   240,     0,     0,     0,     0,     0,     0,     0,     0,
       0,   241,     0,     0,     0,   242,   243,     0,     0,     0,
       0,     0,     0,     0,   244,   132,   245,   235,   236,   237,
       0,   238,     0,     0,   246,   239,     0,   405,     0,     0,
       0,     0,     0,   247,   240,   248,   249,   250,   251,   252,
     253,   254,   255,   256,   241,     0,   257,     0,   242,   243,
     258,     0,     0,     0,     0,     0,     0,   244,   132,   245,
     235,   236,   237,     0,   238,     0,     0,   246,   239,     0,
       0,     0,     0,     0,     0,     0,   247,   240,   248,   249,
     250,   251,   252,   253,   254,   255,   256,   241,     0,   257,
       0,   242,   243,   258,     0,     0,     0,     0,     0,     0,
     244,     0,   245,     0,     0,     0,     0,     0,     0,     0,
     246,   423,     0,     0,     0,     0,     0,     0,     0,   247,
       0,   248,   249,   250,   251,   252,   253,   254,   255,   256,
       0,   132,   257,   235,   236,   237,   258,   238,     0,     0,
       0,   239,     0,     0,     0,     0,     0,     0,     0,     0,
     240,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     241,     0,     0,     0,   242,   243,     0,     0,     0,     0,
       0,     0,     0,   244,   132,   245,  -148,  -148,  -148,     0,
     238,  -148,     0,   246,  -148,     0,     0,     0,     0,     0,
       0,     0,   247,   240,   248,   249,   250,   251,   252,   253,
     254,   255,   256,   241,     0,   257,   455,   242,   243,   258,
       0,     0,     0,     0,     0,     0,   244,   132,  -148,   235,
     236,   237,     0,   238,     0,     0,   246,   239,     0,     0,
       0,     0,     0,     0,     0,  -148,   240,  -148,  -148,  -148,
     251,   252,   253,   254,   255,   256,   241,     0,   257,     0,
     242,   243,   258,     0,     0,     0,     0,     0,     0,   244,
     132,   245,   235,   236,   237,     0,   238,     0,     0,   246,
     239,     0,     0,     0,     0,     0,     0,     0,   247,   240,
     248,   249,   250,   251,   252,   253,   254,   255,   256,   241,
       0,   257,   559,   242,   243,   258,     0,     0,     0,     0,
       0,     0,   244,     0,   245,     0,     0,     0,     0,     0,
       0,     0,   246,     0,     0,     0,     0,     0,     0,     0,
       0,   247,     0,   248,   249,   250,   251,   252,   253,   254,
     255,   256,     0,     0,   257,     0,     0,   565,   258,   132,
       0,   235,   236,   237,     0,   238,     0,     0,     0,   239,
       0,     0,     0,     0,     0,     0,     0,     0,   240,     0,
       0,     0,     0,     0,     0,     0,     0,     0,   241,     0,
       0,     0,   242,   243,     0,     0,     0,     0,     0,     0,
       0,   244,     0,   245,     0,     0,     0,     0,     0,     0,
       0,   246,     0,     0,     0,     0,     0,     0,     0,     0,
     247,     0,   248,   249,   250,   251,   252,   253,   254,   255,
     256,     0,     0,   257,     0,     0,   566,   258,   132,     0,
     235,   236,   237,     0,   238,     0,     0,     0,   239,     0,
       0,     0,     0,     0,     0,     0,     0,   240,     0,     0,
       0,     0,     0,     0,     0,     0,     0,   241,     0,     0,
       0,   242,   243,     0,     0,     0,     0,     0,     0,     0,
     244,     0,   245,     0,     0,     0,     0,     0,     0,     0,
     246,     0,     0,     0,     0,     0,     0,     0,     0,   247,
       0,   248,   249,   250,   251,   252,   253,   254,   255,   256,
       0,     0,   257,     0,     0,   567,   258,   132,     0,   235,
     236,   237,     0,   238,     0,     0,     0,   239,     0,     0,
       0,     0,     0,     0,     0,     0,   240,     0,     0,     0,
       0,     0,     0,     0,     0,     0,   241,     0,     0,     0,
     242,   243,     0,     0,     0,     0,     0,     0,     0,   244,
       0,   245,     0,     0,     0,     0,     0,     0,     0,   246,
       0,     0,     0,     0,     0,     0,     0,     0,   247,     0,
     248,   249,   250,   251,   252,   253,   254,   255,   256,     0,
       0,   257,     0,     0,   569,   258,   132,     0,   235,   236,
     237,     0,   238,     0,     0,     0,   239,     0,     0,     0,
       0,     0,     0,     0,     0,   240,     0,     0,     0,     0,
       0,     0,     0,     0,     0,   241,     0,     0,     0,   242,
     243,     0,     0,     0,     0,     0,     0,     0,   244,   132,
     245,   235,   236,   237,     0,   238,     0,     0,   246,   239,
       0,     0,     0,     0,     0,     0,     0,   247,   240,   248,
     249,   250,   251,   252,   253,   254,   255,   256,   241,     0,
     257,   575,   242,   243,   258,     0,     0,     0,     0,     0,
       0,   244,     0,   245,     0,     0,     0,     0,     0,     0,
       0,   246,     0,     0,     0,     0,     0,     0,     0,     0,
     247,     0,   248,   249,   250,   251,   252,   253,   254,   255,
     256,     0,     0,   257,     0,     0,   578,   258,   132,     0,
     235,   236,   237,     0,   238,     0,     0,     0,   239,     0,
       0,     0,     0,     0,     0,     0,     0,   240,     0,     0,
       0,     0,     0,     0,     0,     0,     0,   241,     0,     0,
       0,   242,   243,     0,     0,     0,     0,     0,     0,     0,
     244,   132,   245,   235,   236,   237,     0,   238,     0,     0,
     246,   239,     0,     0,     0,     0,     0,     0,     0,   247,
     240,   248,   249,   250,   251,   252,   253,   254,   255,   256,
     241,     0,   257,     0,   345,   243,   258,     0,     0,     0,
       0,     0,     0,   244,   132,   245,   235,   236,   237,     0,
     238,     0,     0,   246,   239,     0,     0,     0,     0,     0,
       0,     0,   247,   240,   248,   249,   250,   251,   252,   253,
     254,   255,   256,   241,     0,   257,     0,   421,   243,   258,
       0,     0,     0,     0,     0,     0,   244,   132,   245,   235,
     236,   237,     0,   238,     0,     0,   246,   239,     0,     0,
       0,     0,     0,     0,     0,   247,   240,   248,   249,   250,
     251,   252,   253,   254,   255,   256,   241,     0,   257,     0,
     422,   243,   258,     0,     0,     0,     0,     0,     0,   244,
     132,   245,   235,   236,   237,     0,   238,     0,     0,   246,
     239,     0,     0,     0,     0,     0,     0,     0,   247,   240,
     248,   249,   250,   251,   252,   253,   254,   255,   256,   241,
       0,   257,     0,   440,   243,   258,     0,     0,     0,     0,
       0,     0,   244,   132,   245,   235,   236,   237,     0,   238,
       0,     0,   246,   239,     0,     0,     0,     0,     0,     0,
       0,   247,   240,   248,   249,   250,   251,   252,   253,   254,
     255,   256,   241,     0,   257,     0,   444,   243,   258,     0,
       0,     0,     0,     0,     0,   244,   132,   245,   235,   236,
     237,     0,   238,     0,     0,   246,   239,     0,     0,     0,
       0,     0,     0,     0,   247,   240,   248,   249,   250,   251,
     252,   253,   254,   255,   256,   241,     0,   257,     0,   242,
     243,   258,     0,     0,     0,     0,     0,     0,   244,   132,
       0,   235,   236,   237,     0,   238,     0,     0,   246,     0,
       0,     0,     0,     0,     0,     0,     0,   247,   240,   248,
     249,   250,   251,   252,   253,   254,   255,   256,   241,     0,
     257,     0,   242,   243,   258,     0,     0,     0,     0,     0,
       0,   244,   132,     0,   235,   236,   237,     0,   238,     0,
       0,   246,     0,     0,     0,     0,     0,     0,     0,     0,
     247,   240,   248,   249,   250,   251,   252,   253,   254,   255,
     256,   241,     0,   257,     0,   242,   243,   258,     0,     0,
       0,     0,     0,     0,   244,   132,     0,     0,     0,     0,
       0,   238,     0,     0,   246,     0,     0,     0,     0,     0,
       0,     0,     0,     0,   240,   248,   249,   250,   251,   252,
     253,   254,   255,   256,   241,     0,   257,     0,   242,   243,
     258,     0,     0,     0,     0,     0,     0,   244,     0,     0,
       0,     0,     0,     0,     0,     0,     0,   246,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,   251,   252,   253,   254,   255,   256,     0,     0,   257,
       0,   111,     0,   258,   325,     0,   326,   327,   328,     0,
       0,     0,    20,    21,    22,    23,    24,    25,    26,    27,
      28,    29,    30,    31,    32,    33,    34,    35,    36,    37,
      38,    39,   222,    40,    41,    42,   223,    43,    44,    45,
      46,    47,    48,    49,   224,    50,    51,    52,    53,    54,
      55,    56,    57,    58,    59,    60,    61,    62,   225,    63,
       0,    64,    65,    66,    67,    68,    69,   329,   330,   331,
     332,   333,   334,   335,   336,   337,   111,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,    20,    21,    22,
      23,    24,    25,    26,    27,    28,    29,    30,    31,    32,
      33,    34,    35,    36,    37,    38,    39,   222,    40,    41,
      42,   223,    43,    44,    45,    46,    47,    48,    49,   224,
      50,    51,    52,    53,    54,    55,    56,    57,    58,    59,
      60,    61,    62,   225,    63,     0,    64,    65,    66,    67,
      68,    69,   111,     0,     0,     0,     0,   457,     0,     0,
       0,     0,     0,    20,    21,    22,    23,    24,    25,    26,
      27,    28,    29,    30,    31,    32,    33,    34,    35,    36,
      37,    38,    39,   222,    40,    41,    42,   223,    43,    44,
      45,    46,    47,    48,    49,   224,    50,    51,    52,    53,
      54,    55,    56,    57,    58,    59,    60,    61,    62,   225,
      63,    19,    64,    65,    66,    67,    68,    69,     0,     0,
       0,     0,    20,    21,    22,    23,    24,    25,    26,    27,
      28,    29,    30,    31,    32,    33,    34,    35,    36,    37,
      38,    39,     0,    40,    41,    42,     0,    43,    44,    45,
      46,    47,    48,    49,     0,    50,    51,    52,    53,    54,
      55,    56,    57,    58,    59,    60,    61,    62,   111,    63,
       0,    64,    65,    66,    67,    68,    69,     0,     0,    20,
      21,    22,    23,    24,    25,    26,    27,    28,    29,    30,
      31,    32,    33,    34,    35,    36,    37,    38,    39,     0,
      40,    41,    42,     0,    43,    44,    45,    46,    47,    48,
      49,     0,    50,    51,    52,    53,    54,    55,    56,    57,
      58,    59,    60,    61,    62,     0,    63,     0,    64,    65,
      66,    67,    68,    69
};

static const yytype_int16 yycheck[] =
{
      83,    84,    85,    79,    79,    81,    81,   150,   178,    78,
     277,   212,   289,     8,   184,     9,    81,   317,   272,     7,
     203,    78,    54,    17,    18,   413,    15,     7,     6,    36,
     469,     0,     6,    18,    68,   205,   206,   238,   118,    28,
      68,    17,   118,     7,    64,    89,    45,    30,   173,    38,
      94,   318,   135,    42,    43,    89,    57,    89,   141,    35,
      67,    89,    45,     7,   147,   148,   149,   506,    69,   149,
      90,    85,    61,   149,   513,    73,    48,    49,    76,    93,
      73,    66,   400,    76,   167,     3,    40,   288,    86,   172,
     173,    80,    72,    86,    83,    64,    14,   398,    87,   182,
      85,   177,   177,     0,   405,    93,   100,    85,    72,   104,
     186,    85,   282,    93,   190,   190,   199,   200,   201,   194,
     303,    90,    79,    66,    81,   190,   183,   210,    72,    93,
     518,   214,   207,   208,   209,    85,   413,   213,   308,   208,
     394,   266,    86,    93,   462,   399,   271,    91,    31,    93,
     468,   234,   235,   236,   237,   150,   239,   240,    71,   242,
     548,   118,   245,    87,   247,   248,   249,   250,   251,   252,
     253,   254,   255,   256,   257,   258,   259,   432,   433,   262,
     263,   264,    85,   266,    86,    15,   180,    89,   271,   265,
       1,   260,    85,   150,     3,     6,     7,     6,    28,    73,
      86,    86,    76,    89,    89,    16,   473,   350,    38,   487,
     488,    86,    42,    43,    89,    86,   292,   212,    89,   302,
     177,   304,   522,    87,   524,    50,   183,    86,   185,   186,
      89,    61,    41,   190,    86,   419,   420,    89,    68,   382,
     441,   518,    89,   238,    72,    85,    85,   514,    85,    85,
      25,   208,    85,    83,    63,   212,   213,    87,    85,    85,
      89,    93,   345,   346,    76,   260,    77,    89,   351,     6,
     265,   548,    91,    15,   541,    83,    89,    52,   361,   449,
      85,   238,    57,   366,    15,    85,    28,    84,    94,   372,
      65,    89,   103,   288,    69,   438,    38,    28,    91,    69,
      42,    43,    69,   260,    76,    71,    86,    38,   265,    58,
      58,    42,    43,   396,    37,    86,    94,    64,   401,    61,
     403,    64,   398,   406,    68,    86,    68,    86,    86,   405,
      61,   288,    87,    87,    94,   292,   419,   420,   421,   422,
     423,    83,    84,    72,    85,    87,    77,    78,    79,    80,
      92,    15,    83,    86,    49,   350,    87,   440,    15,    14,
     443,   444,    15,    91,    28,    91,    24,    60,    86,    76,
      74,    28,   154,   456,    38,    37,    91,    44,   461,    77,
     463,    38,   465,    86,    84,    42,    43,   382,   170,   171,
     459,    14,    89,   350,    14,    84,    42,    61,     3,    15,
      84,    15,   406,   398,    61,   209,   403,    89,   487,   562,
     405,    68,    28,   488,   497,   488,   499,   500,   562,    83,
     202,   396,    38,    87,   534,   382,    83,    88,   511,   211,
      87,   262,    88,   215,   216,   234,   519,   520,   220,   104,
     197,   398,   525,   438,   527,    61,   441,   177,   405,   291,
     526,   534,   417,   193,   456,    15,   459,   202,   303,   441,
      -1,    -1,    -1,    -1,   459,    -1,    -1,    83,    28,   292,
       9,    87,    11,    12,    13,   558,    15,    -1,    38,   261,
      19,   438,    42,    43,   441,   568,    -1,    -1,   270,    28,
      -1,    -1,   274,   576,    -1,    -1,    -1,   279,    -1,    38,
      -1,    61,   459,    42,    43,    -1,    -1,    -1,    68,    -1,
      -1,    -1,    51,    -1,    53,    -1,    -1,   299,   300,   301,
      -1,    -1,    61,    83,    -1,    -1,    -1,    87,    -1,    -1,
      -1,    70,    -1,    72,    73,    74,    75,    76,    77,    78,
      79,    80,   324,    -1,    83,    84,    -1,    -1,    87,    -1,
      -1,    -1,    -1,    92,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,   344,    -1,    -1,    -1,    -1,    -1,    -1,   526,
      25,   353,   354,   355,    -1,    -1,    -1,   359,   360,    -1,
     362,    -1,    -1,   365,    25,   367,   368,   369,   370,   371,
      45,   373,   374,   375,   376,   377,   378,    52,   380,   381,
      25,    -1,    57,    -1,    45,    30,    31,   389,   390,    34,
      65,    52,    -1,     9,    69,    11,    12,    13,    -1,    15,
      45,    46,    15,    19,    65,    -1,    -1,    52,    69,    -1,
      -1,    56,    28,    58,    -1,    28,    -1,    -1,    -1,    -1,
      65,    -1,    38,   425,    -1,    38,    42,    43,    -1,    42,
      43,    -1,    -1,    -1,    -1,    51,    -1,    53,    -1,    -1,
      -1,    -1,    -1,   445,   446,    61,   448,    -1,    61,   451,
      -1,   453,   454,    -1,    70,    68,    72,    73,    74,    75,
      76,    77,    78,    79,    80,    -1,    -1,    83,   470,    -1,
      83,    87,    -1,    -1,    87,    -1,    92,    -1,    -1,    -1,
     482,   483,   484,    15,    -1,    -1,    -1,    -1,    -1,    15,
      -1,   493,    -1,   495,   496,    -1,    28,    30,    31,    -1,
     502,    34,    28,   505,    -1,    -1,    38,   509,   510,    -1,
      42,    43,    38,    46,    -1,    -1,    42,    43,    -1,    -1,
      -1,    -1,    -1,    56,    57,    58,   528,   529,   530,    61,
      -1,    -1,    -1,    -1,    -1,    61,    69,    -1,   540,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,   550,   551,
      -1,    83,   554,    -1,   556,    87,    -1,    83,    -1,    -1,
      -1,    87,    -1,     3,     4,     5,     6,     7,   570,     9,
      -1,    -1,   574,    -1,    -1,   577,    -1,    17,    18,    19,
      20,    21,    22,    23,    24,    25,    26,    27,    28,    29,
      30,    31,    32,    33,    34,    35,    36,    -1,    38,    39,
      40,    41,    42,    43,    44,    45,    46,    47,    48,    49,
      50,    51,    52,    53,    54,    55,    56,    57,    58,    59,
      60,    61,    62,    63,    64,    -1,    66,    67,    68,    69,
      70,    71,    -1,    -1,    -1,    -1,    76,    77,    -1,    -1,
      -1,    -1,    -1,    83,    -1,    85,    86,    -1,     3,     4,
       5,     6,     7,    93,     9,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    17,    18,    19,    20,    21,    22,    23,    24,
      25,    26,    27,    28,    29,    30,    31,    32,    33,    34,
      35,    36,    -1,    38,    39,    40,    41,    42,    43,    44,
      45,    46,    47,    48,    49,    50,    51,    52,    53,    54,
      55,    56,    57,    58,    59,    60,    61,    62,    63,    64,
      -1,    66,    67,    68,    69,    70,    71,    -1,    -1,    -1,
      -1,    76,    77,    -1,    -1,    -1,    -1,    -1,    83,    -1,
      85,    86,    -1,     3,     4,     5,     6,     7,    93,     9,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    17,    18,    19,
      20,    21,    22,    23,    24,    25,    26,    27,    28,    29,
      30,    31,    32,    33,    34,    35,    36,    -1,    38,    39,
      40,    41,    42,    43,    44,    45,    46,    47,    48,    49,
      50,    51,    52,    53,    54,    55,    56,    57,    58,    59,
      60,    61,    62,    63,    64,    -1,    66,    67,    68,    69,
      70,    71,    -1,    -1,    -1,    -1,    76,    77,    -1,    -1,
      -1,    -1,    -1,    83,    -1,    85,     3,     4,     5,     6,
       7,    -1,     9,    93,    -1,    -1,    -1,    -1,    -1,    -1,
      17,    18,    19,    20,    21,    22,    23,    24,    25,    26,
      27,    28,    29,    30,    31,    32,    33,    34,    35,    36,
      -1,    38,    39,    40,    41,    42,    43,    44,    45,    46,
      47,    48,    49,    50,    51,    52,    53,    54,    55,    56,
      57,    58,    59,    60,    61,    62,    63,    64,    -1,    66,
      67,    68,    69,    70,    71,    -1,    -1,    -1,    -1,    76,
      77,    -1,    -1,    -1,    -1,    -1,    83,    -1,    85,     3,
       4,     5,     6,     7,    -1,     9,    93,    -1,    -1,    -1,
      -1,    -1,    -1,    17,    18,    19,    20,    21,    22,    23,
      24,    25,    26,    27,    28,    29,    30,    31,    32,    33,
      34,    35,    36,    -1,    38,    39,    40,    41,    42,    43,
      44,    45,    46,    47,    48,    49,    50,    51,    52,    53,
      54,    55,    56,    57,    58,    59,    60,    61,    62,    63,
      64,    -1,    66,    67,    68,    69,    70,    71,    -1,    -1,
      74,    -1,    76,    -1,    -1,    -1,    -1,    -1,    -1,    83,
      -1,    85,     3,     4,     5,     6,     7,    -1,     9,    93,
      -1,    -1,    -1,    -1,    -1,    -1,    17,    18,    19,    20,
      21,    22,    23,    24,    25,    26,    27,    28,    29,    30,
      31,    32,    33,    34,    35,    36,    -1,    38,    39,    40,
      41,    42,    43,    44,    45,    46,    47,    48,    49,    50,
      51,    52,    53,    54,    55,    56,    57,    58,    59,    60,
      61,    62,    63,    64,    -1,    66,    67,    68,    69,    70,
      71,    -1,    -1,    -1,    -1,    76,    77,    -1,    -1,    -1,
      -1,    -1,    83,    -1,    85,     3,     4,     5,     6,     7,
      -1,     9,    93,    -1,    -1,    -1,    -1,    -1,    -1,    17,
      18,    19,    20,    21,    22,    23,    24,    25,    26,    27,
      28,    29,    30,    31,    32,    33,    34,    35,    36,    -1,
      38,    39,    40,    41,    42,    43,    44,    45,    46,    47,
      48,    49,    50,    51,    52,    53,    54,    55,    56,    57,
      58,    59,    60,    61,    62,    63,    64,    -1,    66,    67,
      68,    69,    70,    71,    -1,    -1,    -1,    -1,    76,    -1,
      -1,    -1,    -1,    -1,    -1,    83,    -1,    85,     3,     4,
       5,     6,     7,    -1,     9,    93,    -1,    -1,    -1,    -1,
      -1,    -1,    17,    18,    19,    20,    21,    22,    23,    24,
      25,    26,    27,    28,    29,    30,    31,    32,    33,    34,
      35,    36,    -1,    38,    39,    40,    41,    42,    43,    44,
      45,    46,    47,    48,    49,    50,    51,    52,    53,    54,
      55,    56,    57,    58,    59,    60,    61,    62,    63,    64,
      -1,    66,    67,    68,    69,    70,    71,    -1,    -1,    -1,
      -1,    76,    -1,    -1,    -1,    -1,    -1,    -1,    83,    -1,
      85,     3,     4,     5,     6,     7,    -1,     9,    93,    -1,
      -1,    -1,    -1,    -1,    -1,    17,    18,    19,    20,    21,
      22,    23,    24,    25,    26,    27,    28,    29,    30,    31,
      32,    33,    34,    35,    36,    -1,    38,    39,    40,    41,
      42,    43,    44,    45,    46,    47,    48,    49,    50,    51,
      52,    53,    54,    55,    56,    57,    58,    59,    60,    61,
      62,    63,    64,    -1,    66,    67,    68,    69,    70,    71,
      -1,    -1,    -1,    -1,    76,    -1,    -1,    -1,    -1,    -1,
      -1,    83,     6,    85,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    93,    -1,    17,    18,    19,    20,    21,    22,    23,
      24,    25,    26,    27,    28,    29,    30,    31,    32,    33,
      34,    35,    36,    37,    38,    39,    40,    41,    42,    43,
      44,    45,    46,    47,    48,    49,    50,    51,    52,    53,
      54,    55,    56,    57,    58,    59,    60,    61,    62,    63,
      64,    -1,    66,    67,    68,    69,    70,    71,     9,    -1,
      11,    12,    13,    -1,    15,    -1,    -1,    -1,    19,    -1,
      -1,    -1,    -1,    87,    -1,    -1,    -1,    28,     9,    -1,
      -1,    -1,    -1,    -1,    15,    -1,    -1,    38,    -1,    -1,
      -1,    42,    43,    -1,    -1,    -1,    -1,    28,    -1,    -1,
      51,    -1,    53,    -1,    -1,    -1,    -1,    38,    -1,    -1,
      61,    42,    43,    -1,    -1,    -1,    -1,    -1,    -1,    70,
      51,    72,    73,    74,    75,    76,    77,    78,    79,    80,
      61,     9,    83,    11,    12,    13,    87,    15,    89,    -1,
      -1,    19,    -1,    -1,    22,    23,    77,    78,    79,    80,
      28,    -1,    83,    -1,    32,    33,    87,    -1,    -1,    -1,
      38,    -1,    -1,    -1,    42,    43,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    51,     9,    53,    11,    12,    13,    -1,
      15,    16,    -1,    61,    19,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    70,    28,    72,    73,    74,    75,    76,    77,
      78,    79,    80,    38,    -1,    83,    -1,    42,    43,    87,
      -1,    -1,    -1,    -1,    -1,    -1,    51,     9,    53,    11,
      12,    13,    -1,    15,    -1,    -1,    61,    19,    -1,    21,
      -1,    -1,    -1,    -1,    -1,    70,    28,    72,    73,    74,
      75,    76,    77,    78,    79,    80,    38,    -1,    83,    -1,
      42,    43,    87,    -1,    -1,    -1,    -1,    -1,    -1,    51,
       9,    53,    11,    12,    13,    -1,    15,    -1,    -1,    61,
      19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,    28,
      72,    73,    74,    75,    76,    77,    78,    79,    80,    38,
      -1,    83,    -1,    42,    43,    87,    -1,    -1,    -1,    -1,
      -1,    -1,    51,     9,    53,    11,    12,    13,    -1,    15,
      -1,    -1,    61,    19,    -1,    -1,    -1,    -1,    67,    -1,
      -1,    70,    28,    72,    73,    74,    75,    76,    77,    78,
      79,    80,    38,    -1,    83,    -1,    42,    43,    87,    -1,
      -1,    -1,    -1,    -1,    -1,    51,    -1,    53,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    61,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    70,    -1,    72,    73,    74,    75,
      76,    77,    78,    79,    80,    -1,    -1,    83,    -1,    -1,
      86,    87,     9,    -1,    11,    12,    13,    -1,    15,    -1,
      -1,    -1,    19,    -1,    21,    -1,    -1,    -1,    -1,    -1,
      -1,    28,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    38,    -1,    -1,    -1,    42,    43,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    51,     9,    53,    11,    12,    13,
      -1,    15,    -1,    -1,    61,    19,    -1,    21,    -1,    -1,
      -1,    -1,    -1,    70,    28,    72,    73,    74,    75,    76,
      77,    78,    79,    80,    38,    -1,    83,    -1,    42,    43,
      87,    -1,    -1,    -1,    -1,    -1,    -1,    51,     9,    53,
      11,    12,    13,    -1,    15,    -1,    -1,    61,    19,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    70,    28,    72,    73,
      74,    75,    76,    77,    78,    79,    80,    38,    -1,    83,
      -1,    42,    43,    87,    -1,    -1,    -1,    -1,    -1,    -1,
      51,    -1,    53,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      61,    62,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,
      -1,    72,    73,    74,    75,    76,    77,    78,    79,    80,
      -1,     9,    83,    11,    12,    13,    87,    15,    -1,    -1,
      -1,    19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      28,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      38,    -1,    -1,    -1,    42,    43,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    51,     9,    53,    11,    12,    13,    -1,
      15,    16,    -1,    61,    19,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    70,    28,    72,    73,    74,    75,    76,    77,
      78,    79,    80,    38,    -1,    83,    84,    42,    43,    87,
      -1,    -1,    -1,    -1,    -1,    -1,    51,     9,    53,    11,
      12,    13,    -1,    15,    -1,    -1,    61,    19,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    70,    28,    72,    73,    74,
      75,    76,    77,    78,    79,    80,    38,    -1,    83,    -1,
      42,    43,    87,    -1,    -1,    -1,    -1,    -1,    -1,    51,
       9,    53,    11,    12,    13,    -1,    15,    -1,    -1,    61,
      19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,    28,
      72,    73,    74,    75,    76,    77,    78,    79,    80,    38,
      -1,    83,    84,    42,    43,    87,    -1,    -1,    -1,    -1,
      -1,    -1,    51,    -1,    53,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    61,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    70,    -1,    72,    73,    74,    75,    76,    77,    78,
      79,    80,    -1,    -1,    83,    -1,    -1,    86,    87,     9,
      -1,    11,    12,    13,    -1,    15,    -1,    -1,    -1,    19,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    28,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    38,    -1,
      -1,    -1,    42,    43,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    51,    -1,    53,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    61,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      70,    -1,    72,    73,    74,    75,    76,    77,    78,    79,
      80,    -1,    -1,    83,    -1,    -1,    86,    87,     9,    -1,
      11,    12,    13,    -1,    15,    -1,    -1,    -1,    19,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    28,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    38,    -1,    -1,
      -1,    42,    43,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      51,    -1,    53,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      61,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,
      -1,    72,    73,    74,    75,    76,    77,    78,    79,    80,
      -1,    -1,    83,    -1,    -1,    86,    87,     9,    -1,    11,
      12,    13,    -1,    15,    -1,    -1,    -1,    19,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    28,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    38,    -1,    -1,    -1,
      42,    43,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    51,
      -1,    53,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    61,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,    -1,
      72,    73,    74,    75,    76,    77,    78,    79,    80,    -1,
      -1,    83,    -1,    -1,    86,    87,     9,    -1,    11,    12,
      13,    -1,    15,    -1,    -1,    -1,    19,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    28,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    38,    -1,    -1,    -1,    42,
      43,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    51,     9,
      53,    11,    12,    13,    -1,    15,    -1,    -1,    61,    19,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,    28,    72,
      73,    74,    75,    76,    77,    78,    79,    80,    38,    -1,
      83,    84,    42,    43,    87,    -1,    -1,    -1,    -1,    -1,
      -1,    51,    -1,    53,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    61,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      70,    -1,    72,    73,    74,    75,    76,    77,    78,    79,
      80,    -1,    -1,    83,    -1,    -1,    86,    87,     9,    -1,
      11,    12,    13,    -1,    15,    -1,    -1,    -1,    19,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    28,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    38,    -1,    -1,
      -1,    42,    43,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      51,     9,    53,    11,    12,    13,    -1,    15,    -1,    -1,
      61,    19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,
      28,    72,    73,    74,    75,    76,    77,    78,    79,    80,
      38,    -1,    83,    -1,    42,    43,    87,    -1,    -1,    -1,
      -1,    -1,    -1,    51,     9,    53,    11,    12,    13,    -1,
      15,    -1,    -1,    61,    19,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    70,    28,    72,    73,    74,    75,    76,    77,
      78,    79,    80,    38,    -1,    83,    -1,    42,    43,    87,
      -1,    -1,    -1,    -1,    -1,    -1,    51,     9,    53,    11,
      12,    13,    -1,    15,    -1,    -1,    61,    19,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    70,    28,    72,    73,    74,
      75,    76,    77,    78,    79,    80,    38,    -1,    83,    -1,
      42,    43,    87,    -1,    -1,    -1,    -1,    -1,    -1,    51,
       9,    53,    11,    12,    13,    -1,    15,    -1,    -1,    61,
      19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,    28,
      72,    73,    74,    75,    76,    77,    78,    79,    80,    38,
      -1,    83,    -1,    42,    43,    87,    -1,    -1,    -1,    -1,
      -1,    -1,    51,     9,    53,    11,    12,    13,    -1,    15,
      -1,    -1,    61,    19,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    70,    28,    72,    73,    74,    75,    76,    77,    78,
      79,    80,    38,    -1,    83,    -1,    42,    43,    87,    -1,
      -1,    -1,    -1,    -1,    -1,    51,     9,    53,    11,    12,
      13,    -1,    15,    -1,    -1,    61,    19,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    70,    28,    72,    73,    74,    75,
      76,    77,    78,    79,    80,    38,    -1,    83,    -1,    42,
      43,    87,    -1,    -1,    -1,    -1,    -1,    -1,    51,     9,
      -1,    11,    12,    13,    -1,    15,    -1,    -1,    61,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,    28,    72,
      73,    74,    75,    76,    77,    78,    79,    80,    38,    -1,
      83,    -1,    42,    43,    87,    -1,    -1,    -1,    -1,    -1,
      -1,    51,     9,    -1,    11,    12,    13,    -1,    15,    -1,
      -1,    61,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      70,    28,    72,    73,    74,    75,    76,    77,    78,    79,
      80,    38,    -1,    83,    -1,    42,    43,    87,    -1,    -1,
      -1,    -1,    -1,    -1,    51,     9,    -1,    -1,    -1,    -1,
      -1,    15,    -1,    -1,    61,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    28,    72,    73,    74,    75,    76,
      77,    78,    79,    80,    38,    -1,    83,    -1,    42,    43,
      87,    -1,    -1,    -1,    -1,    -1,    -1,    51,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    61,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    75,    76,    77,    78,    79,    80,    -1,    -1,    83,
      -1,     6,    -1,    87,     9,    -1,    11,    12,    13,    -1,
      -1,    -1,    17,    18,    19,    20,    21,    22,    23,    24,
      25,    26,    27,    28,    29,    30,    31,    32,    33,    34,
      35,    36,    37,    38,    39,    40,    41,    42,    43,    44,
      45,    46,    47,    48,    49,    50,    51,    52,    53,    54,
      55,    56,    57,    58,    59,    60,    61,    62,    63,    64,
      -1,    66,    67,    68,    69,    70,    71,    72,    73,    74,
      75,    76,    77,    78,    79,    80,     6,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    17,    18,    19,
      20,    21,    22,    23,    24,    25,    26,    27,    28,    29,
      30,    31,    32,    33,    34,    35,    36,    37,    38,    39,
      40,    41,    42,    43,    44,    45,    46,    47,    48,    49,
      50,    51,    52,    53,    54,    55,    56,    57,    58,    59,
      60,    61,    62,    63,    64,    -1,    66,    67,    68,    69,
      70,    71,     6,    -1,    -1,    -1,    -1,    77,    -1,    -1,
      -1,    -1,    -1,    17,    18,    19,    20,    21,    22,    23,
      24,    25,    26,    27,    28,    29,    30,    31,    32,    33,
      34,    35,    36,    37,    38,    39,    40,    41,    42,    43,
      44,    45,    46,    47,    48,    49,    50,    51,    52,    53,
      54,    55,    56,    57,    58,    59,    60,    61,    62,    63,
      64,     6,    66,    67,    68,    69,    70,    71,    -1,    -1,
      -1,    -1,    17,    18,    19,    20,    21,    22,    23,    24,
      25,    26,    27,    28,    29,    30,    31,    32,    33,    34,
      35,    36,    -1,    38,    39,    40,    -1,    42,    43,    44,
      45,    46,    47,    48,    -1,    50,    51,    52,    53,    54,
      55,    56,    57,    58,    59,    60,    61,    62,     6,    64,
      -1,    66,    67,    68,    69,    70,    71,    -1,    -1,    17,
      18,    19,    20,    21,    22,    23,    24,    25,    26,    27,
      28,    29,    30,    31,    32,    33,    34,    35,    36,    -1,
      38,    39,    40,    -1,    42,    43,    44,    45,    46,    47,
      48,    -1,    50,    51,    52,    53,    54,    55,    56,    57,
      58,    59,    60,    61,    62,    -1,    64,    -1,    66,    67,
      68,    69,    70,    71
};

/* YYSTOS[STATE-NUM] -- The symbol kind of the accessing symbol of
   state STATE-NUM.  */
static const yytype_uint8 yystos[] =
{
       0,    40,    96,    97,   103,   104,    18,    66,    85,    97,
       0,    64,    90,   101,   105,   106,    66,    97,    97,     6,
      17,    18,    19,    20,    21,    22,    23,    24,    25,    26,
      27,    28,    29,    30,    31,    32,    33,    34,    35,    36,
      38,    39,    40,    42,    43,    44,    45,    46,    47,    48,
      50,    51,    52,    53,    54,    55,    56,    57,    58,    59,
      60,    61,    62,    64,    66,    67,    68,    69,    70,    71,
     149,   150,   151,   204,   101,    17,    35,   102,    25,    30,
      34,    46,    52,    56,    58,    65,    98,   107,   108,   109,
     110,   132,   133,   134,   135,   136,   139,   142,   143,   144,
      97,   101,   101,    86,    89,     3,     6,    41,    63,   152,
      97,     6,   168,   187,   188,   190,   195,   204,    85,   153,
     154,   155,   156,   157,   158,   190,   195,   154,     3,     4,
       5,     7,     9,    17,    20,    26,    27,    29,    39,    41,
      47,    48,    49,    51,    55,    59,    63,    76,    83,    85,
      93,   140,   141,   155,   163,   167,   168,   169,   170,   173,
     174,   175,   178,   181,   182,   183,   187,   203,   137,   138,
     163,   163,    57,    69,   122,   131,   110,    45,    31,   101,
      97,   150,    71,    87,    85,    87,    85,   157,   190,   192,
      89,    73,    76,   159,    72,    50,   145,   146,   147,    85,
      85,    67,   163,   184,   185,    85,    85,    93,    85,    93,
      85,   163,    85,    85,    85,   163,   163,   165,   166,   157,
     163,   190,    37,    41,    49,    63,   176,   177,   189,   195,
     196,   197,   204,   205,    89,    11,    12,    13,    15,    19,
      28,    38,    42,    43,    51,    53,    61,    70,    72,    73,
      74,    75,    76,    77,    78,    79,    80,    83,    87,   203,
      93,   163,    89,    16,    72,    21,    35,    77,   123,   124,
     163,    35,   123,   153,   163,   165,   101,    99,   100,   163,
     168,   195,    35,    77,    86,   165,   195,    86,    91,   161,
     154,    76,    83,   160,   158,   155,    30,    45,   147,   163,
     163,   163,    67,   184,    36,   185,   186,   165,    35,    77,
      86,   165,   111,   112,   113,   114,   115,   116,   155,   171,
     155,   172,   187,   111,   163,     9,    11,    12,    13,    72,
      73,    74,    75,    76,    77,    78,    79,    80,   195,   196,
     200,   201,   202,   190,   163,    42,    89,    84,    86,    94,
      89,    91,   141,   163,   163,   163,   194,   196,   198,   163,
     163,    69,   163,    48,    49,   163,    69,   163,   163,   163,
     163,   163,    74,   163,   163,   163,   163,   163,   163,   164,
     163,   163,    87,   179,   180,   187,   189,   195,   138,   163,
     163,   190,   191,   204,   123,    54,    89,   125,    21,   123,
     125,    68,   148,    89,   148,    21,    71,   165,    86,    86,
     193,   196,     7,    72,   162,   175,   160,   192,    76,    58,
      58,    42,    42,    62,   186,   163,    37,    86,   165,    86,
      86,    94,    64,    64,   106,   148,    86,    86,    87,    94,
      42,    87,    86,    72,    42,   163,   163,   189,   163,    85,
     199,   163,    49,   163,   163,    84,    14,    77,   189,    89,
      94,    91,   125,    24,   124,    60,   129,   191,   125,   129,
     163,   100,   191,    99,    86,   162,    86,    76,   161,    74,
     137,   137,   163,   163,   163,    37,    86,   102,   102,    98,
     122,   131,   189,   163,   200,   163,   163,    68,    84,    92,
      91,   165,   163,   164,   180,   163,   129,   126,   127,   163,
     163,    44,   130,   129,   130,   148,    86,    77,   117,    68,
      68,   112,   116,   113,   116,    68,    89,    68,   163,   163,
     163,    86,    84,   130,    89,    22,    23,    32,    33,   128,
     163,   130,   148,     3,   118,   119,   120,   121,    72,   162,
     163,   163,   106,   106,   163,   190,   163,    84,    92,    84,
     127,   148,    14,   162,    84,    86,    86,    86,    42,    86,
     163,   119,   120,    84,   163,    84,    92,   163,    86
};

/* YYR1[RULE-NUM] -- Symbol kind of the left-hand side of rule RULE-NUM.  */
static const yytype_uint8 yyr1[] =
{
       0,    95,    96,    96,    96,    96,    96,    96,    97,    97,
      98,    98,    98,    98,    99,    99,   100,   100,   101,   101,
     102,   102,   102,   103,   104,   104,   105,   105,   105,   106,
     106,   107,   107,   107,   108,   108,   109,   109,   110,   110,
     110,   110,   110,   111,   111,   112,   112,   113,   113,   114,
     115,   115,   116,   116,   117,   117,   118,   118,   118,   119,
     120,   120,   121,   122,   122,   123,   123,   124,   124,   124,
     125,   125,   126,   126,   127,   128,   128,   128,   128,   128,
     129,   129,   130,   130,   131,   131,   132,   133,   133,   134,
     135,   136,   137,   137,   138,   138,   139,   140,   140,   141,
     142,   143,   143,   144,   145,   145,   146,   146,   147,   147,
     148,   148,   149,   149,   150,   151,   151,   152,   152,   152,
     152,   152,   153,   153,   154,   154,   155,   156,   156,   157,
     157,   158,   158,   159,   159,   159,   160,   160,   160,   161,
     161,   162,   162,   162,   163,   163,   163,   163,   163,   163,
     163,   163,   163,   163,   163,   163,   163,   163,   163,   163,
     163,   163,   163,   163,   163,   163,   163,   163,   163,   163,
     163,   163,   163,   163,   163,   164,   164,   165,   165,   166,
     166,   167,   167,   168,   168,   168,   168,   169,   169,   169,
     169,   169,   169,   169,   169,   169,   169,   169,   169,   170,
     170,   171,   172,   173,   173,   173,   173,   173,   173,   173,
     173,   174,   174,   174,   174,   174,   174,   174,   174,   174,
     174,   175,   176,   176,   177,   177,   178,   179,   179,   180,
     180,   180,   180,   181,   182,   182,   182,   182,   183,   183,
     184,   184,   185,   186,   186,   187,   188,   188,   189,   190,
     191,   191,   192,   192,   193,   194,   195,   196,   196,   197,
     197,   198,   199,   199,   200,   200,   200,   201,   201,   202,
     202,   202,   202,   202,   202,   202,   202,   202,   202,   202,
     202,   203,   203,   204,   204,   204,   204,   204,   204,   204,
     204,   204,   204,   204,   204,   204,   204,   204,   204,   204,
     204,   204,   204,   204,   204,   204,   204,   204,   204,   204,
     204,   204,   204,   204,   204,   204,   204,   204,   204,   204,
     204,   204,   204,   204,   204,   204,   204,   204,   204,   204,
     204,   204,   204,   205,   205,   205,   205
};

/* YYR2[RULE-NUM] -- Number of symbols on the right-hand side of rule RULE-NUM.  */
static const yytype_int8 yyr2[] =
{
       0,     2,     2,     3,     4,     4,     5,     6,     1,     4,
       2,     4,     5,     7,     1,     3,     3,     1,     0,     1,
       1,     1,     0,     2,     0,     4,     2,     3,     2,     0,
       2,     1,     1,     1,     0,     1,     1,     2,     1,     1,
       1,     1,     1,     1,     1,     1,     4,     1,     4,     3,
       2,     1,     0,     3,     2,     0,     1,     3,     0,     1,
       1,     0,     1,     6,     5,     1,     3,     3,     1,     1,
       0,     3,     1,     3,     2,     0,     1,     1,     1,     1,
       0,     2,     0,     2,     7,     6,     4,     1,     0,     4,
       2,     2,     1,     3,     3,     3,     2,     1,     3,     1,
       3,     1,     0,     3,     0,     1,     1,     2,     4,     4,
       0,     2,     1,     3,     2,     1,     1,     1,     1,     1,
       1,     0,     1,     3,     1,     3,     1,     1,     3,     1,
       3,     5,     6,     3,     4,     4,     6,     7,     0,     0,
       2,     0,     1,     1,     3,     3,     3,     2,     3,     3,
       3,     3,     3,     3,     3,     2,     3,     3,     3,     3,
       3,     3,     3,     3,     4,     2,     4,     4,     3,     4,
       6,     3,     4,     3,     1,     0,     1,     1,     3,     0,
       1,     1,     1,     3,     4,     4,     5,     4,     4,     4,
       3,     4,     5,     4,     8,     8,     8,     8,    12,     4,
       4,     2,     3,     1,     1,     3,     1,     1,     1,     1,
       1,     1,     1,     1,     1,     1,     1,     1,     1,     1,
       1,     3,     0,     1,     3,     5,     4,     1,     3,     2,
       1,     3,     2,     3,     5,     7,     7,     9,     5,     4,
       1,     2,     4,     2,     0,     1,     1,     3,     1,     1,
       1,     1,     0,     1,     1,     1,     1,     1,     1,     1,
       1,     2,     3,     0,     1,     1,     3,     1,     1,     1,
       1,     1,     1,     1,     1,     1,     1,     1,     1,     1,
       1,     1,     4,     1,     1,     1,     1,     1,     1,     1,
       1,     1,     1,     1,     1,     1,     1,     1,     1,     1,
       1,     1,     1,     1,     1,     1,     1,     1,     1,     1,
       1,     1,     1,     1,     1,     1,     1,     1,     1,     1,
       1,     1,     1,     1,     1,     1,     1,     1,     1,     1,
       1,     1,     1,     1,     1,     1,     1
};


/* YYDPREC[RULE-NUM] -- Dynamic precedence of rule #RULE-NUM (0 if none).  */
static const yytype_int8 yydprec[] =
{
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     2,     1,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     2,     0,     0,     0,     0,
       0,     0,     1,     1,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0
};

/* YYMERGER[RULE-NUM] -- Index of merging function for rule #RULE-NUM.  */
static const yytype_int8 yymerger[] =
{
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0
};

/* YYIMMEDIATE[RULE-NUM] -- True iff rule #RULE-NUM is not to be deferred, as
   in the case of predicates.  */
static const yybool yyimmediate[] =
{
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0
};

/* YYCONFLP[YYPACT[STATE-NUM]] -- Pointer into YYCONFL of start of
   list of conflicting reductions corresponding to action entry for
   state STATE-NUM in yytable.  0 means no conflicts.  The list in
   yyconfl is terminated by a rule number of 0.  */
static const yytype_int8 yyconflp[] =
{
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       9,     0,     0,    11,     0,     0,     0,     0,     0,     0,
       0,     0,     0,    13,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,    15,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,    17,     0,     0,     0,     0,     0,     0,    19,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     1,
       0,     0,     3,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     5,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     7,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0
};

/* YYCONFL[I] -- lists of conflicting rule numbers, each terminated by
   0, pointed into by YYCONFLP.  */
static const short yyconfl[] =
{
       0,   127,     0,   127,     0,   252,     0,   252,     0,   127,
       0,   127,     0,   127,     0,   253,     0,   253,     0,   253,
       0
};


/* YYLLOC_DEFAULT -- Set CURRENT to span from RHS[1] to RHS[N].
   If N is 0, then set CURRENT to the empty location which ends
   the previous symbol: RHS[0] (always defined).  */

#ifndef YYLLOC_DEFAULT
# define YYLLOC_DEFAULT(Current, Rhs, N)                                \
    do                                                                  \
      if (N)                                                            \
        {                                                               \
          (Current).first_line   = YYRHSLOC (Rhs, 1).first_line;        \
          (Current).first_column = YYRHSLOC (Rhs, 1).first_column;      \
          (Current).last_line    = YYRHSLOC (Rhs, N).last_line;         \
          (Current).last_column  = YYRHSLOC (Rhs, N).last_column;       \
        }                                                               \
      else                                                              \
        {                                                               \
          (Current).first_line   = (Current).last_line   =              \
            YYRHSLOC (Rhs, 0).last_line;                                \
          (Current).first_column = (Current).last_column =              \
            YYRHSLOC (Rhs, 0).last_column;                              \
        }                                                               \
    while (0)
#endif

# define YYRHSLOC(Rhs, K) ((Rhs)[K].yystate.yyloc)



#undef yynerrs
#define yynerrs (yystackp->yyerrcnt)
#undef yychar
#define yychar (yystackp->yyrawchar)
#undef yylval
#define yylval (yystackp->yyval)
#undef yylloc
#define yylloc (yystackp->yyloc)
#define cypher_yynerrs yynerrs
#define cypher_yychar yychar
#define cypher_yylval yylval
#define cypher_yylloc yylloc

enum { YYENOMEM = -2 };

typedef enum { yyok, yyaccept, yyabort, yyerr, yynomem } YYRESULTTAG;

#define YYCHK(YYE)                              \
  do {                                          \
    YYRESULTTAG yychk_flag = YYE;               \
    if (yychk_flag != yyok)                     \
      return yychk_flag;                        \
  } while (0)

/* YYINITDEPTH -- initial size of the parser's stacks.  */
#ifndef YYINITDEPTH
# define YYINITDEPTH 200
#endif

/* YYMAXDEPTH -- maximum size the stacks can grow to (effective only
   if the built-in stack extension method is used).

   Do not make this value too large; the results are undefined if
   SIZE_MAX < YYMAXDEPTH * sizeof (GLRStackItem)
   evaluated with infinite-precision integer arithmetic.  */

#ifndef YYMAXDEPTH
# define YYMAXDEPTH 10000
#endif

/* Minimum number of free items on the stack allowed after an
   allocation.  This is to allow allocation and initialization
   to be completed by functions that call yyexpandGLRStack before the
   stack is expanded, thus insuring that all necessary pointers get
   properly redirected to new data.  */
#define YYHEADROOM 2

#ifndef YYSTACKEXPANDABLE
#  define YYSTACKEXPANDABLE 1
#endif

#if YYSTACKEXPANDABLE
# define YY_RESERVE_GLRSTACK(Yystack)                   \
  do {                                                  \
    if (Yystack->yyspaceLeft < YYHEADROOM)              \
      yyexpandGLRStack (Yystack);                       \
  } while (0)
#else
# define YY_RESERVE_GLRSTACK(Yystack)                   \
  do {                                                  \
    if (Yystack->yyspaceLeft < YYHEADROOM)              \
      yyMemoryExhausted (Yystack);                      \
  } while (0)
#endif

/** State numbers. */
typedef int yy_state_t;

/** Rule numbers. */
typedef int yyRuleNum;

/** Item references. */
typedef short yyItemNum;

typedef struct yyGLRState yyGLRState;
typedef struct yyGLRStateSet yyGLRStateSet;
typedef struct yySemanticOption yySemanticOption;
typedef union yyGLRStackItem yyGLRStackItem;
typedef struct yyGLRStack yyGLRStack;

struct yyGLRState
{
  /** Type tag: always true.  */
  yybool yyisState;
  /** Type tag for yysemantics.  If true, yyval applies, otherwise
   *  yyfirstVal applies.  */
  yybool yyresolved;
  /** Number of corresponding LALR(1) machine state.  */
  yy_state_t yylrState;
  /** Preceding state in this stack */
  yyGLRState* yypred;
  /** Source position of the last token produced by my symbol */
  YYPTRDIFF_T yyposn;
  union {
    /** First in a chain of alternative reductions producing the
     *  nonterminal corresponding to this state, threaded through
     *  yynext.  */
    yySemanticOption* yyfirstVal;
    /** Semantic value for this state.  */
    YYSTYPE yyval;
  } yysemantics;
  /** Source location for this state.  */
  YYLTYPE yyloc;
};

struct yyGLRStateSet
{
  yyGLRState** yystates;
  /** During nondeterministic operation, yylookaheadNeeds tracks which
   *  stacks have actually needed the current lookahead.  During deterministic
   *  operation, yylookaheadNeeds[0] is not maintained since it would merely
   *  duplicate yychar != YYEMPTY.  */
  yybool* yylookaheadNeeds;
  YYPTRDIFF_T yysize;
  YYPTRDIFF_T yycapacity;
};

struct yySemanticOption
{
  /** Type tag: always false.  */
  yybool yyisState;
  /** Rule number for this reduction */
  yyRuleNum yyrule;
  /** The last RHS state in the list of states to be reduced.  */
  yyGLRState* yystate;
  /** The lookahead for this reduction.  */
  int yyrawchar;
  YYSTYPE yyval;
  YYLTYPE yyloc;
  /** Next sibling in chain of options.  To facilitate merging,
   *  options are chained in decreasing order by address.  */
  yySemanticOption* yynext;
};

/** Type of the items in the GLR stack.  The yyisState field
 *  indicates which item of the union is valid.  */
union yyGLRStackItem {
  yyGLRState yystate;
  yySemanticOption yyoption;
};

struct yyGLRStack {
  int yyerrState;
  /* To compute the location of the error token.  */
  yyGLRStackItem yyerror_range[3];

  int yyerrcnt;
  int yyrawchar;
  YYSTYPE yyval;
  YYLTYPE yyloc;

  YYJMP_BUF yyexception_buffer;
  yyGLRStackItem* yyitems;
  yyGLRStackItem* yynextFree;
  YYPTRDIFF_T yyspaceLeft;
  yyGLRState* yysplitPoint;
  yyGLRState* yylastDeleted;
  yyGLRStateSet yytops;
};

#if YYSTACKEXPANDABLE
static void yyexpandGLRStack (yyGLRStack* yystackp);
#endif

_Noreturn static void
yyFail (yyGLRStack* yystackp, YYLTYPE *yylocp, ag_scanner_t scanner, cypher_yy_extra *extra, const char* yymsg)
{
  if (yymsg != YY_NULLPTR)
    yyerror (yylocp, scanner, extra, yymsg);
  YYLONGJMP (yystackp->yyexception_buffer, 1);
}

_Noreturn static void
yyMemoryExhausted (yyGLRStack* yystackp)
{
  YYLONGJMP (yystackp->yyexception_buffer, 2);
}

/** Accessing symbol of state YYSTATE.  */
static inline yysymbol_kind_t
yy_accessing_symbol (yy_state_t yystate)
{
  return YY_CAST (yysymbol_kind_t, yystos[yystate]);
}

#if YYDEBUG || 0
/* The user-facing name of the symbol whose (internal) number is
   YYSYMBOL.  No bounds checking.  */
static const char *yysymbol_name (yysymbol_kind_t yysymbol) YY_ATTRIBUTE_UNUSED;

/* YYTNAME[SYMBOL-NUM] -- String name of the symbol SYMBOL-NUM.
   First, the terminals, then, starting at YYNTOKENS, nonterminals.  */
static const char *const yytname[] =
{
  "\"end of file\"", "error", "\"invalid token\"", "INTEGER", "DECIMAL",
  "STRING", "IDENTIFIER", "PARAMETER", "BQIDENT", "OP", "CHAR", "NOT_EQ",
  "LT_EQ", "GT_EQ", "DOT_DOT", "TYPECAST", "PLUS_EQ", "ALL", "ANALYZE",
  "AND", "ANY_P", "AS", "ASC", "ASCENDING", "BY", "CALL", "CASE",
  "COALESCE", "CONTAINS", "COUNT", "CREATE", "DELETE", "DESC",
  "DESCENDING", "DETACH", "DISTINCT", "ELSE", "END_P", "ENDS", "EXISTS",
  "EXPLAIN", "FALSE_P", "IN", "IS", "LIMIT", "MATCH", "MERGE", "NONE",
  "NOT", "NULL_P", "ON", "OPERATOR", "OPTIONAL", "OR", "ORDER", "REDUCE",
  "REMOVE", "RETURN", "SET", "SINGLE", "SKIP", "STARTS", "THEN", "TRUE_P",
  "UNION", "UNWIND", "VERBOSE", "WHEN", "WHERE", "WITH", "XOR", "YIELD",
  "'='", "'<'", "'>'", "'+'", "'-'", "'*'", "'/'", "'%'", "'^'",
  "UNARY_MINUS", "EQ_TILDE", "'['", "']'", "'('", "')'", "'.'",
  "ACCESS_PATH", "','", "';'", "':'", "'|'", "'{'", "'}'", "$accept",
  "stmt", "cypher_stmt", "call_stmt", "yield_item_list", "yield_item",
  "semicolon_opt", "all_or_distinct", "single_query", "query_part_init",
  "query_part_last", "reading_clause_list", "reading_clause",
  "updating_clause_list_0", "updating_clause_list_1", "updating_clause",
  "subquery_stmt", "subquery_stmt_with_return", "subquery_stmt_no_return",
  "single_subquery", "single_subquery_no_return", "subquery_part_init",
  "cypher_varlen_opt", "cypher_range_opt", "cypher_range_idx",
  "cypher_range_idx_opt", "Iconst", "return", "return_item_list",
  "return_item", "order_by_opt", "sort_item_list", "sort_item",
  "order_opt", "skip_opt", "limit_opt", "with", "match", "optional_opt",
  "unwind", "create", "set", "set_item_list", "set_item", "remove",
  "remove_item_list", "remove_item", "delete", "detach_opt", "merge",
  "merge_actions_opt", "merge_actions", "merge_action", "where_opt",
  "utility_option_list", "utility_option_elem", "utility_option_name",
  "utility_option_arg", "pattern", "path", "anonymous_path",
  "simple_path_opt_parens", "simple_path", "path_node",
  "path_relationship", "path_relationship_body", "label_opt",
  "properties_opt", "expr", "expr_opt", "expr_list", "expr_list_opt",
  "expr_func", "expr_func_norm", "expr_func_subexpr", "expr_subquery",
  "subquery_pattern", "property_value", "expr_atom", "expr_literal", "map",
  "map_keyval_list_opt", "map_keyval_list", "map_projection",
  "map_projection_elem_list", "map_projection_elem", "list",
  "list_comprehension", "expr_case", "expr_case_when_list",
  "expr_case_when", "expr_case_default", "expr_var", "func_name",
  "property_key_name", "var_name", "var_name_alias", "var_name_opt",
  "label_name", "type_name", "symbolic_name", "schema_name",
  "reserved_keyword", "generic_type", "opt_type_modifiers", "any_operator",
  "all_op", "math_op", "qual_op", "safe_keywords", "conflicted_keywords", YY_NULLPTR
};

static const char *
yysymbol_name (yysymbol_kind_t yysymbol)
{
  return yytname[yysymbol];
}
#endif

/** Left-hand-side symbol for rule #YYRULE.  */
static inline yysymbol_kind_t
yylhsNonterm (yyRuleNum yyrule)
{
  return YY_CAST (yysymbol_kind_t, yyr1[yyrule]);
}

#if YYDEBUG

# ifndef YYFPRINTF
#  define YYFPRINTF fprintf
# endif

# define YY_FPRINTF                             \
  YY_IGNORE_USELESS_CAST_BEGIN YY_FPRINTF_

# define YY_FPRINTF_(Args)                      \
  do {                                          \
    YYFPRINTF Args;                             \
    YY_IGNORE_USELESS_CAST_END                  \
  } while (0)

# define YY_DPRINTF                             \
  YY_IGNORE_USELESS_CAST_BEGIN YY_DPRINTF_

# define YY_DPRINTF_(Args)                      \
  do {                                          \
    if (yydebug)                                \
      YYFPRINTF Args;                           \
    YY_IGNORE_USELESS_CAST_END                  \
  } while (0)


/* YYLOCATION_PRINT -- Print the location on the stream.
   This macro was not mandated originally: define only if we know
   we won't break user code: when these are the locations we know.  */

# ifndef YYLOCATION_PRINT

#  if defined YY_LOCATION_PRINT

   /* Temporary convenience wrapper in case some people defined the
      undocumented and private YY_LOCATION_PRINT macros.  */
#   define YYLOCATION_PRINT(File, Loc)  YY_LOCATION_PRINT(File, *(Loc))

#  elif defined YYLTYPE_IS_TRIVIAL && YYLTYPE_IS_TRIVIAL

/* Print *YYLOCP on YYO.  Private, do not rely on its existence. */

YY_ATTRIBUTE_UNUSED
static int
yy_location_print_ (FILE *yyo, YYLTYPE const * const yylocp)
{
  int res = 0;
  int end_col = 0 != yylocp->last_column ? yylocp->last_column - 1 : 0;
  if (0 <= yylocp->first_line)
    {
      res += YYFPRINTF (yyo, "%d", yylocp->first_line);
      if (0 <= yylocp->first_column)
        res += YYFPRINTF (yyo, ".%d", yylocp->first_column);
    }
  if (0 <= yylocp->last_line)
    {
      if (yylocp->first_line < yylocp->last_line)
        {
          res += YYFPRINTF (yyo, "-%d", yylocp->last_line);
          if (0 <= end_col)
            res += YYFPRINTF (yyo, ".%d", end_col);
        }
      else if (0 <= end_col && yylocp->first_column < end_col)
        res += YYFPRINTF (yyo, "-%d", end_col);
    }
  return res;
}

#   define YYLOCATION_PRINT  yy_location_print_

    /* Temporary convenience wrapper in case some people defined the
       undocumented and private YY_LOCATION_PRINT macros.  */
#   define YY_LOCATION_PRINT(File, Loc)  YYLOCATION_PRINT(File, &(Loc))

#  else

#   define YYLOCATION_PRINT(File, Loc) ((void) 0)
    /* Temporary convenience wrapper in case some people defined the
       undocumented and private YY_LOCATION_PRINT macros.  */
#   define YY_LOCATION_PRINT  YYLOCATION_PRINT

#  endif
# endif /* !defined YYLOCATION_PRINT */



/*-----------------------------------.
| Print this symbol's value on YYO.  |
`-----------------------------------*/

static void
yy_symbol_value_print (FILE *yyo,
                       yysymbol_kind_t yykind, YYSTYPE const * const yyvaluep, YYLTYPE const * const yylocationp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  FILE *yyoutput = yyo;
  YY_USE (yyoutput);
  YY_USE (yylocationp);
  YY_USE (scanner);
  YY_USE (extra);
  if (!yyvaluep)
    return;
  YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
  YY_USE (yykind);
  YY_IGNORE_MAYBE_UNINITIALIZED_END
}


/*---------------------------.
| Print this symbol on YYO.  |
`---------------------------*/

static void
yy_symbol_print (FILE *yyo,
                 yysymbol_kind_t yykind, YYSTYPE const * const yyvaluep, YYLTYPE const * const yylocationp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  YYFPRINTF (yyo, "%s %s (",
             yykind < YYNTOKENS ? "token" : "nterm", yysymbol_name (yykind));

  YYLOCATION_PRINT (yyo, yylocationp);
  YYFPRINTF (yyo, ": ");
  yy_symbol_value_print (yyo, yykind, yyvaluep, yylocationp, scanner, extra);
  YYFPRINTF (yyo, ")");
}

# define YY_SYMBOL_PRINT(Title, Kind, Value, Location)                  \
  do {                                                                  \
    if (yydebug)                                                        \
      {                                                                 \
        YY_FPRINTF ((stderr, "%s ", Title));                            \
        yy_symbol_print (stderr, Kind, Value, Location, scanner, extra);        \
        YY_FPRINTF ((stderr, "\n"));                                    \
      }                                                                 \
  } while (0)

static inline void
yy_reduce_print (yybool yynormal, yyGLRStackItem* yyvsp, YYPTRDIFF_T yyk,
                 yyRuleNum yyrule, ag_scanner_t scanner, cypher_yy_extra *extra);

# define YY_REDUCE_PRINT(Args)          \
  do {                                  \
    if (yydebug)                        \
      yy_reduce_print Args;             \
  } while (0)

/* Nonzero means print parse trace.  It is left uninitialized so that
   multiple parsers can coexist.  */
int yydebug;

static void yypstack (yyGLRStack* yystackp, YYPTRDIFF_T yyk)
  YY_ATTRIBUTE_UNUSED;
static void yypdumpstack (yyGLRStack* yystackp)
  YY_ATTRIBUTE_UNUSED;

#else /* !YYDEBUG */

# define YY_DPRINTF(Args) do {} while (yyfalse)
# define YY_SYMBOL_PRINT(Title, Kind, Value, Location)
# define YY_REDUCE_PRINT(Args)

#endif /* !YYDEBUG */



/** Fill in YYVSP[YYLOW1 .. YYLOW0-1] from the chain of states starting
 *  at YYVSP[YYLOW0].yystate.yypred.  Leaves YYVSP[YYLOW1].yystate.yypred
 *  containing the pointer to the next state in the chain.  */
static void yyfillin (yyGLRStackItem *, int, int) YY_ATTRIBUTE_UNUSED;
static void
yyfillin (yyGLRStackItem *yyvsp, int yylow0, int yylow1)
{
  int i;
  yyGLRState *s = yyvsp[yylow0].yystate.yypred;
  for (i = yylow0-1; i >= yylow1; i -= 1)
    {
#if YYDEBUG
      yyvsp[i].yystate.yylrState = s->yylrState;
#endif
      yyvsp[i].yystate.yyresolved = s->yyresolved;
      if (s->yyresolved)
        yyvsp[i].yystate.yysemantics.yyval = s->yysemantics.yyval;
      else
        /* The effect of using yyval or yyloc (in an immediate rule) is
         * undefined.  */
        yyvsp[i].yystate.yysemantics.yyfirstVal = YY_NULLPTR;
      yyvsp[i].yystate.yyloc = s->yyloc;
      s = yyvsp[i].yystate.yypred = s->yypred;
    }
}


/** If yychar is empty, fetch the next token.  */
static inline yysymbol_kind_t
yygetToken (int *yycharp, yyGLRStack* yystackp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  yysymbol_kind_t yytoken;
  YY_USE (scanner);
  YY_USE (extra);
  if (*yycharp == YYEMPTY)
    {
      YY_DPRINTF ((stderr, "Reading a token\n"));
      *yycharp = yylex (&yylval, &yylloc, scanner);
    }
  if (*yycharp <= YYEOF)
    {
      *yycharp = YYEOF;
      yytoken = YYSYMBOL_YYEOF;
      YY_DPRINTF ((stderr, "Now at end of input.\n"));
    }
  else
    {
      yytoken = YYTRANSLATE (*yycharp);
      YY_SYMBOL_PRINT ("Next token is", yytoken, &yylval, &yylloc);
    }
  return yytoken;
}

/* Do nothing if YYNORMAL or if *YYLOW <= YYLOW1.  Otherwise, fill in
 * YYVSP[YYLOW1 .. *YYLOW-1] as in yyfillin and set *YYLOW = YYLOW1.
 * For convenience, always return YYLOW1.  */
static inline int yyfill (yyGLRStackItem *, int *, int, yybool)
     YY_ATTRIBUTE_UNUSED;
static inline int
yyfill (yyGLRStackItem *yyvsp, int *yylow, int yylow1, yybool yynormal)
{
  if (!yynormal && yylow1 < *yylow)
    {
      yyfillin (yyvsp, *yylow, yylow1);
      *yylow = yylow1;
    }
  return yylow1;
}

/** Perform user action for rule number YYN, with RHS length YYRHSLEN,
 *  and top stack item YYVSP.  YYLVALP points to place to put semantic
 *  value ($$), and yylocp points to place for location information
 *  (@$).  Returns yyok for normal return, yyaccept for YYACCEPT,
 *  yyerr for YYERROR, yyabort for YYABORT, yynomem for YYNOMEM.  */
static YYRESULTTAG
yyuserAction (yyRuleNum yyrule, int yyrhslen, yyGLRStackItem* yyvsp,
              yyGLRStack* yystackp, YYPTRDIFF_T yyk,
              YYSTYPE* yyvalp, YYLTYPE *yylocp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  const yybool yynormal YY_ATTRIBUTE_UNUSED = yystackp->yysplitPoint == YY_NULLPTR;
  int yylow = 1;
  YY_USE (yyvalp);
  YY_USE (yylocp);
  YY_USE (scanner);
  YY_USE (extra);
  YY_USE (yyk);
  YY_USE (yyrhslen);
# undef yyerrok
# define yyerrok (yystackp->yyerrState = 0)
# undef YYACCEPT
# define YYACCEPT return yyaccept
# undef YYABORT
# define YYABORT return yyabort
# undef YYNOMEM
# define YYNOMEM return yynomem
# undef YYERROR
# define YYERROR return yyerrok, yyerr
# undef YYRECOVERING
# define YYRECOVERING() (yystackp->yyerrState != 0)
# undef yyclearin
# define yyclearin (yychar = YYEMPTY)
# undef YYFILL
# define YYFILL(N) yyfill (yyvsp, &yylow, (N), yynormal)
# undef YYBACKUP
# define YYBACKUP(Token, Value)                                              \
  return yyerror (yylocp, scanner, extra, YY_("syntax error: cannot back up")),     \
         yyerrok, yyerr

  if (yyrhslen == 0)
    *yyvalp = yyval_default;
  else
    *yyvalp = yyvsp[YYFILL (1-yyrhslen)].yystate.yysemantics.yyval;
  /* Default location. */
  YYLLOC_DEFAULT ((*yylocp), (yyvsp - yyrhslen), yyrhslen);
  yystackp->yyerror_range[1].yystate.yyloc = *yylocp;
  /* If yyk == -1, we are running a deferred action on a temporary
     stack.  In that case, YY_REDUCE_PRINT must not play with YYFILL,
     so pretend the stack is "normal". */
  YY_REDUCE_PRINT ((yynormal || yyk == -1, yyvsp, yyk, yyrule, scanner, extra));
  switch (yyrule)
    {
  case 2: /* stmt: cypher_stmt semicolon_opt  */
#line 354 "src/backend/cypher_gram.y"
        {
            /*
             * If there is no transition for the lookahead token and the
             * clauses can be reduced to single_query, the parsing is
             * considered successful although it actually isn't.
             *
             * For example, when `MATCH ... CREATE ... MATCH ... ;` query is
             * being parsed, there is no transition for the second `MATCH ...`
             * because the query is wrong but `MATCH .. CREATE ...` is correct
             * so it will be reduced to query_part_last anyway even if there
             * are more tokens to read.
             *
             * Throw syntax error in this case.
             */
            if (yychar != YYEOF)
            {
                yyerror(&yylloc, scanner, extra, "syntax error");
            }

            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = NULL;
        }
#line 2888 "src/backend/cypher_gram.c"
    break;

  case 3: /* stmt: EXPLAIN cypher_stmt semicolon_opt  */
#line 377 "src/backend/cypher_gram.y"
        {
            if (yychar != YYEOF)
            {
                yyerror(&yylloc, scanner, extra, "syntax error");
            }
            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = (Node *)make_explain_stmt(NIL);
        }
#line 2901 "src/backend/cypher_gram.c"
    break;

  case 4: /* stmt: EXPLAIN VERBOSE cypher_stmt semicolon_opt  */
#line 386 "src/backend/cypher_gram.y"
        {
            if (yychar != YYEOF)
            {
                yyerror(&yylloc, scanner, extra, "syntax error");
            }
            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = (Node *)make_explain_stmt(
                list_make1(makeDefElem("verbose", NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc))));
        }
#line 2915 "src/backend/cypher_gram.c"
    break;

  case 5: /* stmt: EXPLAIN ANALYZE cypher_stmt semicolon_opt  */
#line 396 "src/backend/cypher_gram.y"
        {
            if (yychar != YYEOF)
            {
                yyerror(&yylloc, scanner, extra, "syntax error");
            }
            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = (Node *)make_explain_stmt(
                list_make1(makeDefElem("analyze", NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc))));
        }
#line 2929 "src/backend/cypher_gram.c"
    break;

  case 6: /* stmt: EXPLAIN ANALYZE VERBOSE cypher_stmt semicolon_opt  */
#line 406 "src/backend/cypher_gram.y"
        {
            if (yychar != YYEOF)
                yyerror(&yylloc, scanner, extra, "syntax error");
            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = (Node *)make_explain_stmt(
                list_make2(makeDefElem("analyze", NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc)),
                          makeDefElem("verbose", NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc))));
        }
#line 2942 "src/backend/cypher_gram.c"
    break;

  case 7: /* stmt: EXPLAIN '(' utility_option_list ')' cypher_stmt semicolon_opt  */
#line 415 "src/backend/cypher_gram.y"
        {
            if (yychar != YYEOF)
            {
                yyerror(&yylloc, scanner, extra, "syntax error");
            }
            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = (Node *)make_explain_stmt((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list));
        }
#line 2955 "src/backend/cypher_gram.c"
    break;

  case 8: /* cypher_stmt: single_query  */
#line 427 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 2963 "src/backend/cypher_gram.c"
    break;

  case 9: /* cypher_stmt: cypher_stmt UNION all_or_distinct cypher_stmt  */
#line 431 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1(make_set_op(SETOP_UNION, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.boolean), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list)));
        }
#line 2971 "src/backend/cypher_gram.c"
    break;

  case 10: /* call_stmt: CALL expr_func_norm  */
#line 438 "src/backend/cypher_gram.y"
        {
            cypher_call *n = make_ag_node(cypher_call);
            n->funccall = castNode (FuncCall, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));

            ((*yyvalp).node) = (Node *)n;
        }
#line 2982 "src/backend/cypher_gram.c"
    break;

  case 11: /* call_stmt: CALL expr_var '.' expr_func_norm  */
#line 445 "src/backend/cypher_gram.y"
        {
            cypher_call *n = make_ag_node(cypher_call);
            FuncCall *fc = (FuncCall*)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            ColumnRef *cr = (ColumnRef*)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            List *fields = cr->fields;
            String *string = linitial(fields);

            /*
             * A function can only be qualified with a single schema. So, we
             * check to see that the function isn't already qualified. There
             * may be unforeseen cases where we might need to remove this in
             * the future.
             */
            if (list_length(fc->funcname) == 1)
            {
                fc->funcname = lcons(string, fc->funcname);
                ((*yyvalp).node) = (Node*)fc;
            }
            else
            {
                ereport(ERROR,
                        (errcode(ERRCODE_SYNTAX_ERROR),
                            errmsg("function already qualified"),
                            ag_scanner_errposition((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc), scanner)));
            }

            n->funccall = fc;
            ((*yyvalp).node) = (Node *)n;
        }
#line 3016 "src/backend/cypher_gram.c"
    break;

  case 12: /* call_stmt: CALL expr_func_norm YIELD yield_item_list where_opt  */
#line 475 "src/backend/cypher_gram.y"
        {
            cypher_call *n = make_ag_node(cypher_call);
            n->funccall = castNode (FuncCall, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node));
            n->yield_items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            n->where = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            ((*yyvalp).node) = (Node *)n;
        }
#line 3028 "src/backend/cypher_gram.c"
    break;

  case 13: /* call_stmt: CALL expr_var '.' expr_func_norm YIELD yield_item_list where_opt  */
#line 483 "src/backend/cypher_gram.y"
        {
            cypher_call *n = make_ag_node(cypher_call);
            FuncCall *fc = (FuncCall*)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            ColumnRef *cr = (ColumnRef*)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node);
            List *fields = cr->fields;
            String *string = linitial(fields);

            /*
             * A function can only be qualified with a single schema. So, we
             * check to see that the function isn't already qualified. There
             * may be unforeseen cases where we might need to remove this in
             * the future.
             */
            if (list_length(fc->funcname) == 1)
            {
                fc->funcname = lcons(string, fc->funcname);
                ((*yyvalp).node) = (Node*)fc;
            }
            else
            {
                ereport(ERROR,
                        (errcode(ERRCODE_SYNTAX_ERROR),
                            errmsg("function already qualified"),
                            ag_scanner_errposition((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-6)].yystate.yyloc), scanner)));
            }

            n->funccall = fc;
            n->yield_items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            n->where = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            ((*yyvalp).node) = (Node *)n;
        }
#line 3064 "src/backend/cypher_gram.c"
    break;

  case 14: /* yield_item_list: yield_item  */
#line 518 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3072 "src/backend/cypher_gram.c"
    break;

  case 15: /* yield_item_list: yield_item_list ',' yield_item  */
#line 522 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3080 "src/backend/cypher_gram.c"
    break;

  case 16: /* yield_item: expr AS var_name_alias  */
#line 529 "src/backend/cypher_gram.y"
        {
            ResTarget *n;

            n = makeNode(ResTarget);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            n->indirection = NIL;
            n->val = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3096 "src/backend/cypher_gram.c"
    break;

  case 17: /* yield_item: expr  */
#line 541 "src/backend/cypher_gram.y"
        {
            ResTarget *n;

            n = makeNode(ResTarget);
            n->name = NULL;
            n->indirection = NIL;
            n->val = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3112 "src/backend/cypher_gram.c"
    break;

  case 20: /* all_or_distinct: ALL  */
#line 561 "src/backend/cypher_gram.y"
    {
        ((*yyvalp).boolean) = true;
    }
#line 3120 "src/backend/cypher_gram.c"
    break;

  case 21: /* all_or_distinct: DISTINCT  */
#line 565 "src/backend/cypher_gram.y"
    {
        ((*yyvalp).boolean) = false;
    }
#line 3128 "src/backend/cypher_gram.c"
    break;

  case 22: /* all_or_distinct: %empty  */
#line 569 "src/backend/cypher_gram.y"
    {
        ((*yyvalp).boolean) = false;
    }
#line 3136 "src/backend/cypher_gram.c"
    break;

  case 23: /* single_query: query_part_init query_part_last  */
#line 581 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list));
        }
#line 3144 "src/backend/cypher_gram.c"
    break;

  case 24: /* query_part_init: %empty  */
#line 588 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 3152 "src/backend/cypher_gram.c"
    break;

  case 25: /* query_part_init: query_part_init reading_clause_list updating_clause_list_0 with  */
#line 592 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend(list_concat(list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3160 "src/backend/cypher_gram.c"
    break;

  case 26: /* query_part_last: reading_clause_list updating_clause_list_1  */
#line 599 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list));
        }
#line 3168 "src/backend/cypher_gram.c"
    break;

  case 27: /* query_part_last: reading_clause_list updating_clause_list_0 return  */
#line 603 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend(list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3176 "src/backend/cypher_gram.c"
    break;

  case 28: /* query_part_last: reading_clause_list call_stmt  */
#line 607 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node)));
        }
#line 3184 "src/backend/cypher_gram.c"
    break;

  case 29: /* reading_clause_list: %empty  */
#line 614 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 3192 "src/backend/cypher_gram.c"
    break;

  case 30: /* reading_clause_list: reading_clause_list reading_clause  */
#line 618 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3200 "src/backend/cypher_gram.c"
    break;

  case 34: /* updating_clause_list_0: %empty  */
#line 631 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 3208 "src/backend/cypher_gram.c"
    break;

  case 36: /* updating_clause_list_1: updating_clause  */
#line 639 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3216 "src/backend/cypher_gram.c"
    break;

  case 37: /* updating_clause_list_1: updating_clause_list_1 updating_clause  */
#line 643 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3224 "src/backend/cypher_gram.c"
    break;

  case 43: /* subquery_stmt: subquery_stmt_with_return  */
#line 658 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3232 "src/backend/cypher_gram.c"
    break;

  case 44: /* subquery_stmt: subquery_stmt_no_return  */
#line 662 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3240 "src/backend/cypher_gram.c"
    break;

  case 45: /* subquery_stmt_with_return: single_subquery  */
#line 669 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3248 "src/backend/cypher_gram.c"
    break;

  case 46: /* subquery_stmt_with_return: subquery_stmt_with_return UNION all_or_distinct subquery_stmt_with_return  */
#line 673 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1(make_set_op(SETOP_UNION, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.boolean), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list)));
        }
#line 3256 "src/backend/cypher_gram.c"
    break;

  case 47: /* subquery_stmt_no_return: single_subquery_no_return  */
#line 680 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3264 "src/backend/cypher_gram.c"
    break;

  case 48: /* subquery_stmt_no_return: subquery_stmt_no_return UNION all_or_distinct subquery_stmt_no_return  */
#line 684 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1(make_subquery_returnless_set_op(SETOP_UNION, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.boolean), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list)));
        }
#line 3272 "src/backend/cypher_gram.c"
    break;

  case 49: /* single_subquery: subquery_part_init reading_clause_list return  */
#line 691 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node)));
        }
#line 3280 "src/backend/cypher_gram.c"
    break;

  case 50: /* single_subquery_no_return: subquery_part_init reading_clause_list  */
#line 698 "src/backend/cypher_gram.y"
        {
            cypher_return *n;

            /*
             * since subqueries allow return-less clauses, we add a
             * return node manually to reflect that syntax
             */
            n = make_default_return_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
            ((*yyvalp).list) = list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list), n));
        }
#line 3295 "src/backend/cypher_gram.c"
    break;

  case 51: /* single_subquery_no_return: subquery_pattern  */
#line 709 "src/backend/cypher_gram.y"
        {
            cypher_return *n;

            n = make_default_return_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
            ((*yyvalp).list) = lappend(list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node)), n);
        }
#line 3306 "src/backend/cypher_gram.c"
    break;

  case 52: /* subquery_part_init: %empty  */
#line 719 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 3314 "src/backend/cypher_gram.c"
    break;

  case 53: /* subquery_part_init: subquery_part_init reading_clause_list with  */
#line 723 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend(list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));    
        }
#line 3322 "src/backend/cypher_gram.c"
    break;

  case 54: /* cypher_varlen_opt: '*' cypher_range_opt  */
#line 730 "src/backend/cypher_gram.y"
        {
            A_Indices *n = (A_Indices *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);

            if (n->lidx == NULL)
                n->lidx = make_int_const(1, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));

            if (n->uidx != NULL)
            {
                A_Const    *lidx = (A_Const *) n->lidx;
                A_Const    *uidx = (A_Const *) n->uidx;

                if (lidx->val.ival.ival > uidx->val.ival.ival)
                    ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR),
                                    errmsg("invalid range"),
                                    ag_scanner_errposition((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc), scanner)));
            }
            ((*yyvalp).node) = (Node *) n;
        }
#line 3345 "src/backend/cypher_gram.c"
    break;

  case 55: /* cypher_varlen_opt: %empty  */
#line 749 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 3353 "src/backend/cypher_gram.c"
    break;

  case 56: /* cypher_range_opt: cypher_range_idx  */
#line 756 "src/backend/cypher_gram.y"
        {
            A_Indices  *n;

            n = makeNode(A_Indices);
            n->lidx = copyObject((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
            n->uidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            ((*yyvalp).node) = (Node *) n;
        }
#line 3366 "src/backend/cypher_gram.c"
    break;

  case 57: /* cypher_range_opt: cypher_range_idx_opt DOT_DOT cypher_range_idx_opt  */
#line 765 "src/backend/cypher_gram.y"
        {
            A_Indices  *n;

            n = makeNode(A_Indices);
            n->lidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->uidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            ((*yyvalp).node) = (Node *) n;
        }
#line 3379 "src/backend/cypher_gram.c"
    break;

  case 58: /* cypher_range_opt: %empty  */
#line 774 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *) makeNode(A_Indices);
        }
#line 3387 "src/backend/cypher_gram.c"
    break;

  case 59: /* cypher_range_idx: Iconst  */
#line 781 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_int_const((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.integer), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 3395 "src/backend/cypher_gram.c"
    break;

  case 61: /* cypher_range_idx_opt: %empty  */
#line 788 "src/backend/cypher_gram.y"
                                                        { ((*yyvalp).node) = NULL; }
#line 3401 "src/backend/cypher_gram.c"
    break;

  case 63: /* return: RETURN DISTINCT return_item_list order_by_opt skip_opt limit_opt  */
#line 799 "src/backend/cypher_gram.y"
        {
            cypher_return *n;

            n = make_ag_node(cypher_return);
            n->distinct = true;
            n->items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list);
            n->order_by = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list);
            n->skip = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->limit = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3418 "src/backend/cypher_gram.c"
    break;

  case 64: /* return: RETURN return_item_list order_by_opt skip_opt limit_opt  */
#line 812 "src/backend/cypher_gram.y"
        {
            cypher_return *n;

            n = make_ag_node(cypher_return);
            n->distinct = false;
            n->items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list);
            n->order_by = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list);
            n->skip = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->limit = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3435 "src/backend/cypher_gram.c"
    break;

  case 65: /* return_item_list: return_item  */
#line 829 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3443 "src/backend/cypher_gram.c"
    break;

  case 66: /* return_item_list: return_item_list ',' return_item  */
#line 833 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3451 "src/backend/cypher_gram.c"
    break;

  case 67: /* return_item: expr AS var_name_alias  */
#line 840 "src/backend/cypher_gram.y"
        {
            ResTarget *n;

            n = makeNode(ResTarget);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            n->indirection = NIL;
            n->val = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3467 "src/backend/cypher_gram.c"
    break;

  case 68: /* return_item: expr  */
#line 852 "src/backend/cypher_gram.y"
        {
            ResTarget *n;

            n = makeNode(ResTarget);
            n->name = NULL;
            n->indirection = NIL;
            n->val = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3483 "src/backend/cypher_gram.c"
    break;

  case 69: /* return_item: '*'  */
#line 864 "src/backend/cypher_gram.y"
        {
            ColumnRef *cr;
            ResTarget *rt;

            cr = makeNode(ColumnRef);
            cr->fields = list_make1(makeNode(A_Star));
            cr->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            rt = makeNode(ResTarget);
            rt->name = NULL;
            rt->indirection = NIL;
            rt->val = (Node *)cr;
            rt->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)rt;
        }
#line 3504 "src/backend/cypher_gram.c"
    break;

  case 70: /* order_by_opt: %empty  */
#line 884 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 3512 "src/backend/cypher_gram.c"
    break;

  case 71: /* order_by_opt: ORDER BY sort_item_list  */
#line 888 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3520 "src/backend/cypher_gram.c"
    break;

  case 72: /* sort_item_list: sort_item  */
#line 895 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3528 "src/backend/cypher_gram.c"
    break;

  case 73: /* sort_item_list: sort_item_list ',' sort_item  */
#line 899 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3536 "src/backend/cypher_gram.c"
    break;

  case 74: /* sort_item: expr order_opt  */
#line 906 "src/backend/cypher_gram.y"
        {
            SortBy *n;

            n = makeNode(SortBy);
            n->node = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->sortby_dir = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.integer);
            n->sortby_nulls = SORTBY_NULLS_DEFAULT;
            n->useOp = NIL;
            n->location = -1; /* no operator */

            ((*yyvalp).node) = (Node *)n;
        }
#line 3553 "src/backend/cypher_gram.c"
    break;

  case 75: /* order_opt: %empty  */
#line 922 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).integer) = SORTBY_DEFAULT; /* is the same with SORTBY_ASC */
        }
#line 3561 "src/backend/cypher_gram.c"
    break;

  case 76: /* order_opt: ASC  */
#line 926 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).integer) = SORTBY_ASC;
        }
#line 3569 "src/backend/cypher_gram.c"
    break;

  case 77: /* order_opt: ASCENDING  */
#line 930 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).integer) = SORTBY_ASC;
        }
#line 3577 "src/backend/cypher_gram.c"
    break;

  case 78: /* order_opt: DESC  */
#line 934 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).integer) = SORTBY_DESC;
        }
#line 3585 "src/backend/cypher_gram.c"
    break;

  case 79: /* order_opt: DESCENDING  */
#line 938 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).integer) = SORTBY_DESC;
        }
#line 3593 "src/backend/cypher_gram.c"
    break;

  case 80: /* skip_opt: %empty  */
#line 945 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 3601 "src/backend/cypher_gram.c"
    break;

  case 81: /* skip_opt: SKIP expr  */
#line 949 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
        }
#line 3609 "src/backend/cypher_gram.c"
    break;

  case 82: /* limit_opt: %empty  */
#line 956 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 3617 "src/backend/cypher_gram.c"
    break;

  case 83: /* limit_opt: LIMIT expr  */
#line 960 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
        }
#line 3625 "src/backend/cypher_gram.c"
    break;

  case 84: /* with: WITH DISTINCT return_item_list order_by_opt skip_opt limit_opt where_opt  */
#line 967 "src/backend/cypher_gram.y"
        {
            cypher_with *n;

            /* check expressions are aliased */
            validate_return_item_aliases((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list), scanner);

            n = make_ag_node(cypher_with);
            n->distinct = true;
            n->items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list);
            n->order_by = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list);
            n->skip = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->limit = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->where = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3646 "src/backend/cypher_gram.c"
    break;

  case 85: /* with: WITH return_item_list order_by_opt skip_opt limit_opt where_opt  */
#line 984 "src/backend/cypher_gram.y"
        {
            cypher_with *n;

            /* check expressions are aliased */
            validate_return_item_aliases((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list), scanner);

            n = make_ag_node(cypher_with);
            n->distinct = false;
            n->items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list);
            n->order_by = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list);
            n->skip = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->limit = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->where = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3667 "src/backend/cypher_gram.c"
    break;

  case 86: /* match: optional_opt MATCH pattern where_opt  */
#line 1008 "src/backend/cypher_gram.y"
        {
            cypher_match *n;

            n = make_ag_node(cypher_match);
            n->optional = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.boolean);
            n->pattern = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            n->where = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3682 "src/backend/cypher_gram.c"
    break;

  case 87: /* optional_opt: OPTIONAL  */
#line 1022 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).boolean) = true;
        }
#line 3690 "src/backend/cypher_gram.c"
    break;

  case 88: /* optional_opt: %empty  */
#line 1026 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).boolean) = false;
        }
#line 3698 "src/backend/cypher_gram.c"
    break;

  case 89: /* unwind: UNWIND expr AS var_name_alias  */
#line 1034 "src/backend/cypher_gram.y"
        {
            ResTarget  *res;
            cypher_unwind *n;

            res = makeNode(ResTarget);
            res->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            res->val = (Node *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            res->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            n = make_ag_node(cypher_unwind);
            n->target = res;
            ((*yyvalp).node) = (Node *) n;
        }
#line 3716 "src/backend/cypher_gram.c"
    break;

  case 90: /* create: CREATE pattern  */
#line 1054 "src/backend/cypher_gram.y"
        {
            cypher_create *n;

            n = make_ag_node(cypher_create);
            n->pattern = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3729 "src/backend/cypher_gram.c"
    break;

  case 91: /* set: SET set_item_list  */
#line 1070 "src/backend/cypher_gram.y"
        {
            cypher_set *n;

            n = make_ag_node(cypher_set);
            n->items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            n->is_remove = false;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3744 "src/backend/cypher_gram.c"
    break;

  case 92: /* set_item_list: set_item  */
#line 1084 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3752 "src/backend/cypher_gram.c"
    break;

  case 93: /* set_item_list: set_item_list ',' set_item  */
#line 1088 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3760 "src/backend/cypher_gram.c"
    break;

  case 94: /* set_item: expr '=' expr  */
#line 1095 "src/backend/cypher_gram.y"
        {
            cypher_set_item *n;

            n = make_ag_node(cypher_set_item);
            n->prop = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->expr = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->is_add = false;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3776 "src/backend/cypher_gram.c"
    break;

  case 95: /* set_item: expr PLUS_EQ expr  */
#line 1107 "src/backend/cypher_gram.y"
        {
            cypher_set_item *n;

            n = make_ag_node(cypher_set_item);
            n->prop = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->expr = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->is_add = true;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3792 "src/backend/cypher_gram.c"
    break;

  case 96: /* remove: REMOVE remove_item_list  */
#line 1122 "src/backend/cypher_gram.y"
        {
            cypher_set *n;

            n = make_ag_node(cypher_set);
            n->items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            n->is_remove = true;
             n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3807 "src/backend/cypher_gram.c"
    break;

  case 97: /* remove_item_list: remove_item  */
#line 1136 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3815 "src/backend/cypher_gram.c"
    break;

  case 98: /* remove_item_list: remove_item_list ',' remove_item  */
#line 1140 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3823 "src/backend/cypher_gram.c"
    break;

  case 99: /* remove_item: expr  */
#line 1147 "src/backend/cypher_gram.y"
        {
            cypher_set_item *n;

            n = make_ag_node(cypher_set_item);
            n->prop = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->expr = make_null_const(-1);
            n->is_add = false;

            ((*yyvalp).node) = (Node *)n;
        }
#line 3838 "src/backend/cypher_gram.c"
    break;

  case 100: /* delete: detach_opt DELETE expr_list  */
#line 1165 "src/backend/cypher_gram.y"
        {
            cypher_delete *n;

            n = make_ag_node(cypher_delete);
            n->detach = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.boolean);
            n->exprs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3853 "src/backend/cypher_gram.c"
    break;

  case 101: /* detach_opt: DETACH  */
#line 1179 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).boolean) = true;
        }
#line 3861 "src/backend/cypher_gram.c"
    break;

  case 102: /* detach_opt: %empty  */
#line 1183 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).boolean) = false;
        }
#line 3869 "src/backend/cypher_gram.c"
    break;

  case 103: /* merge: MERGE path merge_actions_opt  */
#line 1193 "src/backend/cypher_gram.y"
        {
            cypher_merge *n;

            n = make_ag_node(cypher_merge);
            n->path = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->on_match = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions).on_match;
            n->on_create = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions).on_create;

            ((*yyvalp).node) = (Node *)n;
        }
#line 3884 "src/backend/cypher_gram.c"
    break;

  case 104: /* merge_actions_opt: %empty  */
#line 1207 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).merge_actions).on_match = NIL;
            ((*yyvalp).merge_actions).on_create = NIL;
        }
#line 3893 "src/backend/cypher_gram.c"
    break;

  case 105: /* merge_actions_opt: merge_actions  */
#line 1212 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).merge_actions) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions);
        }
#line 3901 "src/backend/cypher_gram.c"
    break;

  case 106: /* merge_actions: merge_action  */
#line 1219 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).merge_actions) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions);
        }
#line 3909 "src/backend/cypher_gram.c"
    break;

  case 107: /* merge_actions: merge_actions merge_action  */
#line 1223 "src/backend/cypher_gram.y"
        {
            if ((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions).on_match != NIL)
            {
                if ((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.merge_actions).on_match != NIL)
                    ereport(ERROR,
                            (errcode(ERRCODE_SYNTAX_ERROR),
                             errmsg("ON MATCH SET specified more than once")));
                ((*yyvalp).merge_actions).on_match = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions).on_match;
                ((*yyvalp).merge_actions).on_create = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.merge_actions).on_create;
            }
            else
            {
                if ((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.merge_actions).on_create != NIL)
                    ereport(ERROR,
                            (errcode(ERRCODE_SYNTAX_ERROR),
                             errmsg("ON CREATE SET specified more than once")));
                ((*yyvalp).merge_actions).on_create = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions).on_create;
                ((*yyvalp).merge_actions).on_match = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.merge_actions).on_match;
            }
        }
#line 3934 "src/backend/cypher_gram.c"
    break;

  case 108: /* merge_action: ON MATCH SET set_item_list  */
#line 1247 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).merge_actions).on_match = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            ((*yyvalp).merge_actions).on_create = NIL;
        }
#line 3943 "src/backend/cypher_gram.c"
    break;

  case 109: /* merge_action: ON CREATE SET set_item_list  */
#line 1252 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).merge_actions).on_match = NIL;
            ((*yyvalp).merge_actions).on_create = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3952 "src/backend/cypher_gram.c"
    break;

  case 110: /* where_opt: %empty  */
#line 1264 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 3960 "src/backend/cypher_gram.c"
    break;

  case 111: /* where_opt: WHERE expr  */
#line 1268 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
        }
#line 3968 "src/backend/cypher_gram.c"
    break;

  case 112: /* utility_option_list: utility_option_elem  */
#line 1275 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3976 "src/backend/cypher_gram.c"
    break;

  case 113: /* utility_option_list: utility_option_list ',' utility_option_elem  */
#line 1279 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3984 "src/backend/cypher_gram.c"
    break;

  case 114: /* utility_option_elem: utility_option_name utility_option_arg  */
#line 1286 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeDefElem((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.string), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 3992 "src/backend/cypher_gram.c"
    break;

  case 115: /* utility_option_name: IDENTIFIER  */
#line 1293 "src/backend/cypher_gram.y"
        {
            char *modified_name = downcase_truncate_identifier((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string), strlen((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)),
                                                               true);
            ((*yyvalp).string) = modified_name;
        }
#line 4002 "src/backend/cypher_gram.c"
    break;

  case 116: /* utility_option_name: safe_keywords  */
#line 1299 "src/backend/cypher_gram.y"
        {
            char *name = pstrdup((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword));
            char *modified_name = downcase_truncate_identifier(name,
                                                               strlen(name),
                                                               true);
            ((*yyvalp).string) = modified_name;
        }
#line 4014 "src/backend/cypher_gram.c"
    break;

  case 117: /* utility_option_arg: IDENTIFIER  */
#line 1310 "src/backend/cypher_gram.y"
        {
            char *modified_val = downcase_truncate_identifier((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string), strlen((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)),
                                                              true);
            ((*yyvalp).node) = (Node *)makeString(modified_val);
        }
#line 4024 "src/backend/cypher_gram.c"
    break;

  case 118: /* utility_option_arg: INTEGER  */
#line 1316 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeInteger((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.integer));
        }
#line 4032 "src/backend/cypher_gram.c"
    break;

  case 119: /* utility_option_arg: TRUE_P  */
#line 1320 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeString("true");
        }
#line 4040 "src/backend/cypher_gram.c"
    break;

  case 120: /* utility_option_arg: FALSE_P  */
#line 1324 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeString("false");
        }
#line 4048 "src/backend/cypher_gram.c"
    break;

  case 121: /* utility_option_arg: %empty  */
#line 1328 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 4056 "src/backend/cypher_gram.c"
    break;

  case 122: /* pattern: path  */
#line 1340 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4064 "src/backend/cypher_gram.c"
    break;

  case 123: /* pattern: pattern ',' path  */
#line 1344 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4072 "src/backend/cypher_gram.c"
    break;

  case 125: /* path: var_name '=' anonymous_path  */
#line 1353 "src/backend/cypher_gram.y"
        {
            cypher_path *p;

            p = (cypher_path *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            p->var_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string);
            p->parsed_var_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string);
            p->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)p;
        }
#line 4087 "src/backend/cypher_gram.c"
    break;

  case 126: /* anonymous_path: simple_path_opt_parens  */
#line 1368 "src/backend/cypher_gram.y"
        {
            cypher_path *n;

            n = make_ag_node(cypher_path);
            n->path = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            n->var_name = NULL;
            n->parsed_var_name = NULL;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4103 "src/backend/cypher_gram.c"
    break;

  case 128: /* simple_path_opt_parens: '(' simple_path ')'  */
#line 1384 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
        }
#line 4111 "src/backend/cypher_gram.c"
    break;

  case 129: /* simple_path: path_node  */
#line 1391 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4119 "src/backend/cypher_gram.c"
    break;

  case 130: /* simple_path: simple_path path_relationship path_node  */
#line 1395 "src/backend/cypher_gram.y"
        {
            /* pgadj: retain raw A_Indices, no AGE VLE lowering. */
            ((*yyvalp).list) = lappend(lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4128 "src/backend/cypher_gram.c"
    break;

  case 131: /* path_node: '(' var_name_opt label_opt properties_opt ')'  */
#line 1403 "src/backend/cypher_gram.y"
        {
            cypher_node *n;

            n = make_ag_node(cypher_node);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.string);
            n->parsed_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.string);
            n->label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string);
            n->parsed_label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string);
            n->use_equals = false;
            n->props = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4147 "src/backend/cypher_gram.c"
    break;

  case 132: /* path_node: '(' var_name_opt label_opt '=' properties_opt ')'  */
#line 1418 "src/backend/cypher_gram.y"
        {
            cypher_node *n;

            n = make_ag_node(cypher_node);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.string);
            n->parsed_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.string);
            n->label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.string);
            n->parsed_label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.string);
            n->use_equals = true;
            n->props = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4166 "src/backend/cypher_gram.c"
    break;

  case 133: /* path_relationship: '-' path_relationship_body '-'  */
#line 1436 "src/backend/cypher_gram.y"
        {
            cypher_relationship *n = (cypher_relationship *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            n->dir = CYPHER_REL_DIR_NONE;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
        }
#line 4179 "src/backend/cypher_gram.c"
    break;

  case 134: /* path_relationship: '-' path_relationship_body '-' '>'  */
#line 1445 "src/backend/cypher_gram.y"
        {
            cypher_relationship *n = (cypher_relationship *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);

            n->dir = CYPHER_REL_DIR_RIGHT;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
        }
#line 4192 "src/backend/cypher_gram.c"
    break;

  case 135: /* path_relationship: '<' '-' path_relationship_body '-'  */
#line 1454 "src/backend/cypher_gram.y"
        {
            cypher_relationship *n = (cypher_relationship *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            n->dir = CYPHER_REL_DIR_LEFT;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
        }
#line 4205 "src/backend/cypher_gram.c"
    break;

  case 136: /* path_relationship_body: '[' var_name_opt label_opt cypher_varlen_opt properties_opt ']'  */
#line 1466 "src/backend/cypher_gram.y"
        {
            cypher_relationship *n;

            n = make_ag_node(cypher_relationship);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.string);
            n->parsed_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.string);
            n->label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.string);
            n->parsed_label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.string);
            n->varlen = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->use_equals = false;
            n->props = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4224 "src/backend/cypher_gram.c"
    break;

  case 137: /* path_relationship_body: '[' var_name_opt label_opt cypher_varlen_opt '=' properties_opt ']'  */
#line 1481 "src/backend/cypher_gram.y"
        {
            cypher_relationship *n;

            n = make_ag_node(cypher_relationship);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.string);
            n->parsed_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.string);
            n->label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.string);
            n->parsed_label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.string);
            n->varlen = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->use_equals = true;
            n->props = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4243 "src/backend/cypher_gram.c"
    break;

  case 138: /* path_relationship_body: %empty  */
#line 1497 "src/backend/cypher_gram.y"
        {
            cypher_relationship *n;

            n = make_ag_node(cypher_relationship);
            n->name = NULL;
            n->parsed_name = NULL;
            n->label = NULL;
            n->parsed_label = NULL;
            n->varlen = NULL;
            n->use_equals = false;
            n->props = NULL;

            ((*yyvalp).node) = (Node *)n;
        }
#line 4262 "src/backend/cypher_gram.c"
    break;

  case 139: /* label_opt: %empty  */
#line 1515 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).string) = NULL;
        }
#line 4270 "src/backend/cypher_gram.c"
    break;

  case 140: /* label_opt: ':' label_name  */
#line 1519 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).string) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
        }
#line 4278 "src/backend/cypher_gram.c"
    break;

  case 141: /* properties_opt: %empty  */
#line 1526 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 4286 "src/backend/cypher_gram.c"
    break;

  case 143: /* properties_opt: PARAMETER  */
#line 1531 "src/backend/cypher_gram.y"
        {
            cypher_param *n;

            n = make_ag_node(cypher_param);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4300 "src/backend/cypher_gram.c"
    break;

  case 144: /* expr: expr OR expr  */
#line 1549 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_or_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4308 "src/backend/cypher_gram.c"
    break;

  case 145: /* expr: expr AND expr  */
#line 1553 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_and_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4316 "src/backend/cypher_gram.c"
    break;

  case 146: /* expr: expr XOR expr  */
#line 1557 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_xor_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4324 "src/backend/cypher_gram.c"
    break;

  case 147: /* expr: NOT expr  */
#line 1561 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_not_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4332 "src/backend/cypher_gram.c"
    break;

  case 148: /* expr: expr '=' expr  */
#line 1565 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), "=", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4340 "src/backend/cypher_gram.c"
    break;

  case 149: /* expr: expr NOT_EQ expr  */
#line 1569 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), "<>", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4348 "src/backend/cypher_gram.c"
    break;

  case 150: /* expr: expr '<' expr  */
#line 1573 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), "<", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4356 "src/backend/cypher_gram.c"
    break;

  case 151: /* expr: expr LT_EQ expr  */
#line 1577 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), "<=", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4364 "src/backend/cypher_gram.c"
    break;

  case 152: /* expr: expr '>' expr  */
#line 1581 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), ">", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4372 "src/backend/cypher_gram.c"
    break;

  case 153: /* expr: expr GT_EQ expr  */
#line 1585 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), ">=", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4380 "src/backend/cypher_gram.c"
    break;

  case 154: /* expr: expr qual_op expr  */
#line 1589 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *) makeA_Expr(AEXPR_OP, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4388 "src/backend/cypher_gram.c"
    break;

  case 155: /* expr: qual_op expr  */
#line 1593 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *) makeA_Expr(AEXPR_OP, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4396 "src/backend/cypher_gram.c"
    break;

  case 156: /* expr: expr '+' expr  */
#line 1597 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "+", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4404 "src/backend/cypher_gram.c"
    break;

  case 157: /* expr: expr '-' expr  */
#line 1601 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "-", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4412 "src/backend/cypher_gram.c"
    break;

  case 158: /* expr: expr '*' expr  */
#line 1605 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "*", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4420 "src/backend/cypher_gram.c"
    break;

  case 159: /* expr: expr '/' expr  */
#line 1609 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "/", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4428 "src/backend/cypher_gram.c"
    break;

  case 160: /* expr: expr '%' expr  */
#line 1613 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "%", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4436 "src/backend/cypher_gram.c"
    break;

  case 161: /* expr: expr '^' expr  */
#line 1617 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "^", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4444 "src/backend/cypher_gram.c"
    break;

  case 162: /* expr: expr IN expr  */
#line 1621 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_IN, "=", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4452 "src/backend/cypher_gram.c"
    break;

  case 163: /* expr: expr IS NULL_P  */
#line 1625 "src/backend/cypher_gram.y"
        {
            NullTest *n;

            n = makeNode(NullTest);
            n->arg = (Expr *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->nulltesttype = IS_NULL;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4467 "src/backend/cypher_gram.c"
    break;

  case 164: /* expr: expr IS NOT NULL_P  */
#line 1636 "src/backend/cypher_gram.y"
        {
            NullTest *n;

            n = makeNode(NullTest);
            n->arg = (Expr *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->nulltesttype = IS_NOT_NULL;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4482 "src/backend/cypher_gram.c"
    break;

  case 165: /* expr: '-' expr  */
#line 1647 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = do_negate((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4490 "src/backend/cypher_gram.c"
    break;

  case 166: /* expr: expr STARTS WITH expr  */
#line 1651 "src/backend/cypher_gram.y"
        {
            cypher_string_match *n;

            n = make_ag_node(cypher_string_match);
            n->operation = CSMO_STARTS_WITH;
            n->lhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->rhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4506 "src/backend/cypher_gram.c"
    break;

  case 167: /* expr: expr ENDS WITH expr  */
#line 1663 "src/backend/cypher_gram.y"
        {
            cypher_string_match *n;

            n = make_ag_node(cypher_string_match);
            n->operation = CSMO_ENDS_WITH;
            n->lhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->rhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4522 "src/backend/cypher_gram.c"
    break;

  case 168: /* expr: expr CONTAINS expr  */
#line 1675 "src/backend/cypher_gram.y"
        {
            cypher_string_match *n;

            n = make_ag_node(cypher_string_match);
            n->operation = CSMO_CONTAINS;
            n->lhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->rhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4538 "src/backend/cypher_gram.c"
    break;

  case 169: /* expr: expr '[' expr ']'  */
#line 1687 "src/backend/cypher_gram.y"
        {
            A_Indices *i;

            i = makeNode(A_Indices);
            i->is_slice = false;
            i->lidx = NULL;
            i->uidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = append_indirection((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (Node *)i);
        }
#line 4553 "src/backend/cypher_gram.c"
    break;

  case 170: /* expr: expr '[' expr_opt DOT_DOT expr_opt ']'  */
#line 1698 "src/backend/cypher_gram.y"
        {
            A_Indices *i;

            i = makeNode(A_Indices);
            i->is_slice = true;
            i->lidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            i->uidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = append_indirection((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (Node *)i);
        }
#line 4568 "src/backend/cypher_gram.c"
    break;

  case 171: /* expr: expr '.' expr  */
#line 1716 "src/backend/cypher_gram.y"
        {
            /*
             * This checks for the grammar rule -
             *     expr '.' property_key_name
             * where the expr can be anything.
             * Note: A property_key_name ends up as a ColumnRef.
             * Note: We restrict some of what the expr can be, for now. More may
             *       need to be added later to loosen the restrictions. Or, it
             *       may need to be removed.
             */
            if (IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), ColumnRef) &&
                (IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), ExtensibleNode) ||
                 IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), ColumnRef) ||
                 IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), A_Indirection)))
            {
                ColumnRef *cr = (ColumnRef*)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
                List *fields = cr->fields;
                String *string = linitial(fields);

                ((*yyvalp).node) = append_indirection((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (Node*)string);
            }
            /*
             * This checks for the grammar rule -
             *    symbolic_name '.' expr
             * Where expr is a function call.
             * Note: symbolic_name ends up as a ColumnRef
             */
            else if (IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), FuncCall) && IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), ColumnRef))
            {
                FuncCall *fc = (FuncCall*)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
                ColumnRef *cr = (ColumnRef*)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
                List *fields = cr->fields;
                String *string = linitial(fields);

                /*
                 * A function can only be qualified with a single schema. So, we
                 * check to see that the function isn't already qualified. There
                 * may be unforeseen cases where we might need to remove this in
                 * the future.
                 */
                if (list_length(fc->funcname) == 1)
                {
                    fc->funcname = lcons(string, fc->funcname);
                    ((*yyvalp).node) = (Node*)fc;
                }
                else
                    ereport(ERROR,
                            (errcode(ERRCODE_SYNTAX_ERROR),
                             errmsg("function already qualified"),
                             ag_scanner_errposition((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc), scanner)));
            }
            /* allow a function to be used as a parent of an indirection */
            else if (IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), FuncCall) && IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), ColumnRef))
            {
                ColumnRef *cr = (ColumnRef*)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
                List *fields = cr->fields;
                String *string = linitial(fields);

                ((*yyvalp).node) = append_indirection((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (Node*)string);
            }
            /* allow indirection with a typecast */
            else if ((IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), ColumnRef) || IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), A_Indirection)) && 
                     (IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), ExtensibleNode) &&
                      is_ag_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), cypher_typecast)))
            {
                cypher_typecast *tc = (cypher_typecast *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);

                if (IsA(tc->expr, ColumnRef))
                {
                    ColumnRef *cr = (ColumnRef *)tc->expr;
                    List *fields = cr->fields;
                    String *string = linitial(fields);

                    tc->expr = append_indirection((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (Node *)string);

                    ((*yyvalp).node) = (Node *)tc;
                }
                else
                {
                    ereport(ERROR,
                            (errcode(ERRCODE_SYNTAX_ERROR),
                             errmsg("invalid indirection syntax"),
                             ag_scanner_errposition((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc), scanner)));
                }
            }
            else if (IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), FuncCall) && IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), A_Indirection))
            {
                ereport(ERROR,
                            (errcode(ERRCODE_SYNTAX_ERROR),
                             errmsg("not supported A_Indirection indirection"),
                             ag_scanner_errposition((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc), scanner)));
            }
            /*
             * All other types of expression indirections are currently not
             * supported
             */
            else
            {
                ereport(ERROR,
                        (errcode(ERRCODE_SYNTAX_ERROR),
                         errmsg("invalid indirection syntax"),
                         ag_scanner_errposition((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc), scanner)));
            }
        }
#line 4677 "src/backend/cypher_gram.c"
    break;

  case 172: /* expr: expr '-' '>' expr  */
#line 1821 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "->", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
        }
#line 4685 "src/backend/cypher_gram.c"
    break;

  case 173: /* expr: expr TYPECAST generic_type  */
#line 1825 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_typecast_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4693 "src/backend/cypher_gram.c"
    break;

  case 175: /* expr_opt: %empty  */
#line 1833 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 4701 "src/backend/cypher_gram.c"
    break;

  case 177: /* expr_list: expr  */
#line 1841 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4709 "src/backend/cypher_gram.c"
    break;

  case 178: /* expr_list: expr_list ',' expr  */
#line 1845 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4717 "src/backend/cypher_gram.c"
    break;

  case 179: /* expr_list_opt: %empty  */
#line 1852 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 4725 "src/backend/cypher_gram.c"
    break;

  case 183: /* expr_func_norm: func_name '(' ')'  */
#line 1865 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_function_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), NIL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
        }
#line 4733 "src/backend/cypher_gram.c"
    break;

  case 184: /* expr_func_norm: func_name '(' expr_list ')'  */
#line 1869 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_function_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
        }
#line 4741 "src/backend/cypher_gram.c"
    break;

  case 185: /* expr_func_norm: func_name '(' '*' ')'  */
#line 1874 "src/backend/cypher_gram.y"
        {
            /*
             * We consider AGGREGATE(*) to invoke a parameterless
             * aggregate.  This does the right thing for COUNT(*),
             * and there are no other aggregates in SQL that accept
             * '*' as parameter.
             *
             * The FuncCall node is marked agg_star = true by make_star_function_expr,
             * so that later processing can detect what the argument
             * really was.
             */
            FuncCall *n = (FuncCall *)make_star_function_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), NIL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc));
            ((*yyvalp).node) = (Node *)n;
         }
#line 4760 "src/backend/cypher_gram.c"
    break;

  case 186: /* expr_func_norm: func_name '(' DISTINCT expr_list ')'  */
#line 1889 "src/backend/cypher_gram.y"
        {
            FuncCall *n = (FuncCall *)make_distinct_function_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yyloc));
            ((*yyvalp).node) = (Node *)n;
        }
#line 4769 "src/backend/cypher_gram.c"
    break;

  case 187: /* expr_func_subexpr: COALESCE '(' expr_list ')'  */
#line 1897 "src/backend/cypher_gram.y"
        {
            CoalesceExpr *c;

            c = makeNode(CoalesceExpr);
            c->args = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            c->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);
            ((*yyvalp).node) = (Node *) c;
        }
#line 4782 "src/backend/cypher_gram.c"
    break;

  case 188: /* expr_func_subexpr: EXISTS '(' anonymous_path ')'  */
#line 1906 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_exists_pattern_sublink((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc));
        }
#line 4790 "src/backend/cypher_gram.c"
    break;

  case 189: /* expr_func_subexpr: EXISTS '(' property_value ')'  */
#line 1910 "src/backend/cypher_gram.y"
        {
            FuncCall *n;
            n = makeFuncCall(list_make1(makeString("exists")),
                                    list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node)), COERCE_SQL_SYNTAX, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));

            ((*yyvalp).node) = (Node *)node_to_agtype((Node *)n, "boolean", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));

        }
#line 4803 "src/backend/cypher_gram.c"
    break;

  case 190: /* expr_func_subexpr: COUNT '(' ')'  */
#line 1919 "src/backend/cypher_gram.y"
                {
            ((*yyvalp).node) = make_function_expr(list_make1(makeString("count")), NIL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
		}
#line 4811 "src/backend/cypher_gram.c"
    break;

  case 191: /* expr_func_subexpr: COUNT '(' expr_list ')'  */
#line 1923 "src/backend/cypher_gram.y"
                {
            ((*yyvalp).node) = make_function_expr(list_make1(makeString("count")), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
		}
#line 4819 "src/backend/cypher_gram.c"
    break;

  case 192: /* expr_func_subexpr: COUNT '(' DISTINCT expr_list ')'  */
#line 1927 "src/backend/cypher_gram.y"
                {
            FuncCall *n = (FuncCall *)make_distinct_function_expr(
									  list_make1(makeString("count")), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yyloc));
            ((*yyvalp).node) = (Node *)n;
        }
#line 4829 "src/backend/cypher_gram.c"
    break;

  case 193: /* expr_func_subexpr: COUNT '(' '*' ')'  */
#line 1933 "src/backend/cypher_gram.y"
                {
            FuncCall *n = (FuncCall *)make_star_function_expr(
									  list_make1(makeString("count")), NIL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc));
            ((*yyvalp).node) = (Node *)n;
		}
#line 4839 "src/backend/cypher_gram.c"
    break;

  case 194: /* expr_func_subexpr: ALL '(' expr IN expr WHERE expr ')'  */
#line 1939 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_predicate_function_node(CPFK_ALL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yyloc));
        }
#line 4847 "src/backend/cypher_gram.c"
    break;

  case 195: /* expr_func_subexpr: ANY_P '(' expr IN expr WHERE expr ')'  */
#line 1943 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_predicate_function_node(CPFK_ANY, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yyloc));
        }
#line 4855 "src/backend/cypher_gram.c"
    break;

  case 196: /* expr_func_subexpr: NONE '(' expr IN expr WHERE expr ')'  */
#line 1947 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_predicate_function_node(CPFK_NONE, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yyloc));
        }
#line 4863 "src/backend/cypher_gram.c"
    break;

  case 197: /* expr_func_subexpr: SINGLE '(' expr IN expr WHERE expr ')'  */
#line 1951 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_predicate_function_node(CPFK_SINGLE, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yyloc));
        }
#line 4871 "src/backend/cypher_gram.c"
    break;

  case 198: /* expr_func_subexpr: REDUCE '(' var_name '=' expr ',' var_name IN expr '|' expr ')'  */
#line 1955 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_reduce_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-9)].yystate.yysemantics.yyval.string), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.string), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-11)].yystate.yyloc));
        }
#line 4879 "src/backend/cypher_gram.c"
    break;

  case 199: /* expr_subquery: EXISTS '{' subquery_stmt '}'  */
#line 1962 "src/backend/cypher_gram.y"
        {
            cypher_sub_query *sub;
            SubLink    *n;

            sub = make_ag_node(cypher_sub_query);
            sub->kind = CSP_EXISTS;
            sub->query = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);

            n = makeNode(SubLink);

            n->subLinkType = EXISTS_SUBLINK;
            n->subLinkId = 0;
            n->testexpr = NULL;
            n->operName = NIL;
            n->subselect = (Node *) sub;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);
            ((*yyvalp).node) = (Node *)node_to_agtype((Node *)n, "boolean", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc));
        }
#line 4902 "src/backend/cypher_gram.c"
    break;

  case 200: /* expr_subquery: COUNT '{' subquery_stmt '}'  */
#line 1981 "src/backend/cypher_gram.y"
        {
            SubLink    *n;
            cypher_sub_query *sub;
            cypher_return *r;
            ResTarget *rt;
            FuncCall *func;

            func = (FuncCall *)make_star_function_expr(
								list_make1(makeString("count")), NIL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc));

            rt = makeNode(ResTarget);
            rt->name = NULL;
            rt->indirection = NIL;
            rt->val = (Node *)func;
            rt->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);

            r = make_ag_node(cypher_return);
            r->items = list_make1((Node *)rt);

            sub = make_ag_node(cypher_sub_query);
            sub->query = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), r);

            n = makeNode(SubLink);
            n->subLinkType = EXPR_SUBLINK;
            n->subLinkId = 0;
            n->testexpr = NULL;
            n->operName = NIL;
            n->subselect = (Node *)sub;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);

            ((*yyvalp).node) = (Node *) n;
        }
#line 4939 "src/backend/cypher_gram.c"
    break;

  case 201: /* subquery_pattern: anonymous_path where_opt  */
#line 2017 "src/backend/cypher_gram.y"
        {
            cypher_match *n;

            n = make_ag_node(cypher_match);
            n->pattern = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node));
            n->where = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4953 "src/backend/cypher_gram.c"
    break;

  case 202: /* property_value: expr_var '.' property_key_name  */
#line 2030 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = append_indirection((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (Node *)makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
        }
#line 4961 "src/backend/cypher_gram.c"
    break;

  case 204: /* expr_atom: PARAMETER  */
#line 2038 "src/backend/cypher_gram.y"
        {
            cypher_param *n;

            n = make_ag_node(cypher_param);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4975 "src/backend/cypher_gram.c"
    break;

  case 205: /* expr_atom: '(' expr ')'  */
#line 2048 "src/backend/cypher_gram.y"
        {
            Node *n = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            if (is_ag_node(n, cypher_comparison_aexpr) ||
                is_ag_node(n, cypher_comparison_boolexpr))
            {
                n = (Node *)node_to_agtype(n, "boolean", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
            }
            ((*yyvalp).node) = n;
        }
#line 4990 "src/backend/cypher_gram.c"
    break;

  case 206: /* expr_atom: anonymous_path  */
#line 2059 "src/backend/cypher_gram.y"
        {
            /*
             * Bare pattern in expression context is semantically
             * equivalent to EXISTS(pattern).  Example:
             *   WHERE (a)-[:KNOWS]->(b)
             * becomes
             *   WHERE EXISTS((a)-[:KNOWS]->(b))
             */
            ((*yyvalp).node) = make_exists_pattern_sublink((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5005 "src/backend/cypher_gram.c"
    break;

  case 211: /* expr_literal: INTEGER  */
#line 2077 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_int_const((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.integer), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5013 "src/backend/cypher_gram.c"
    break;

  case 212: /* expr_literal: DECIMAL  */
#line 2081 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_float_const((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5021 "src/backend/cypher_gram.c"
    break;

  case 213: /* expr_literal: STRING  */
#line 2085 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_string_const((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5029 "src/backend/cypher_gram.c"
    break;

  case 214: /* expr_literal: TRUE_P  */
#line 2089 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_bool_const(true, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5037 "src/backend/cypher_gram.c"
    break;

  case 215: /* expr_literal: FALSE_P  */
#line 2093 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_bool_const(false, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5045 "src/backend/cypher_gram.c"
    break;

  case 216: /* expr_literal: NULL_P  */
#line 2097 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = make_null_const((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5053 "src/backend/cypher_gram.c"
    break;

  case 221: /* map: '{' map_keyval_list_opt '}'  */
#line 2108 "src/backend/cypher_gram.y"
        {
            cypher_map *n;

            n = make_ag_node(cypher_map);
            n->keyvals = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            /*
             * By default, a Cypher map literal preserves keys whose
             * values are null (openCypher / Neo4j semantics: e.g.
             * RETURN {a: null} yields {a: null}, not {}). CREATE and
             * SET = override this to false on the top-level property
             * map in cypher_clause.c so null properties are stripped
             * on write; a nested map value is its own node and keeps
             * this default, preserving its null-valued keys.
             */
            n->keep_null = true;

            ((*yyvalp).node) = (Node *)n;
        }
#line 5076 "src/backend/cypher_gram.c"
    break;

  case 222: /* map_keyval_list_opt: %empty  */
#line 2130 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 5084 "src/backend/cypher_gram.c"
    break;

  case 224: /* map_keyval_list: property_key_name ':' expr  */
#line 2138 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make2(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5092 "src/backend/cypher_gram.c"
    break;

  case 225: /* map_keyval_list: map_keyval_list ',' property_key_name ':' expr  */
#line 2142 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend(lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list), makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string))), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5100 "src/backend/cypher_gram.c"
    break;

  case 226: /* map_projection: expr_var '{' map_projection_elem_list '}'  */
#line 2149 "src/backend/cypher_gram.y"
        {
            cypher_map_projection *n;

            n = make_ag_node(cypher_map_projection);
            n->map_var = (ColumnRef *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->map_elements = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5115 "src/backend/cypher_gram.c"
    break;

  case 227: /* map_projection_elem_list: map_projection_elem  */
#line 2163 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5123 "src/backend/cypher_gram.c"
    break;

  case 228: /* map_projection_elem_list: map_projection_elem_list ',' map_projection_elem  */
#line 2167 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5131 "src/backend/cypher_gram.c"
    break;

  case 229: /* map_projection_elem: '.' property_key_name  */
#line 2174 "src/backend/cypher_gram.y"
        {
            cypher_map_projection_element *n;

            n = make_ag_node(cypher_map_projection_element);
            n->type = PROPERTY_SELECTOR;
            n->key = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            n->value = NULL;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5147 "src/backend/cypher_gram.c"
    break;

  case 230: /* map_projection_elem: expr_var  */
#line 2186 "src/backend/cypher_gram.y"
        {
            cypher_map_projection_element *n;

            n = make_ag_node(cypher_map_projection_element);
            n->type = VARIABLE_SELECTOR;
            n->key = NULL;
            n->value = (Node *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5163 "src/backend/cypher_gram.c"
    break;

  case 231: /* map_projection_elem: property_key_name ':' expr  */
#line 2198 "src/backend/cypher_gram.y"
        {
            cypher_map_projection_element *n;

            n = make_ag_node(cypher_map_projection_element);
            n->type = LITERAL_ENTRY;
            n->key = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string);
            n->value = (Node *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5179 "src/backend/cypher_gram.c"
    break;

  case 232: /* map_projection_elem: '.' '*'  */
#line 2210 "src/backend/cypher_gram.y"
        {
            cypher_map_projection_element *n;

            n = make_ag_node(cypher_map_projection_element);
            n->type = ALL_PROPERTIES_SELECTOR;
            n->key = NULL;
            n->value = NULL;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5195 "src/backend/cypher_gram.c"
    break;

  case 233: /* list: '[' expr_list_opt ']'  */
#line 2225 "src/backend/cypher_gram.y"
        {
            cypher_list *n;

            n = make_ag_node(cypher_list);
            n->elems = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5208 "src/backend/cypher_gram.c"
    break;

  case 234: /* list_comprehension: '[' expr IN expr ']'  */
#line 2242 "src/backend/cypher_gram.y"
        {
            /*
             * If the first expr is not a ColumnRef(variable), then the rule
             * should evaluate as an IN operator.
             */
            if (!IsA((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), ColumnRef))
            {
                ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_IN, "=", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
            }

            ((*yyvalp).node) = build_list_comprehension_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), NULL, NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yyloc));
        }
#line 5225 "src/backend/cypher_gram.c"
    break;

  case 235: /* list_comprehension: '[' expr IN expr WHERE expr ']'  */
#line 2255 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_list_comprehension_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-6)].yystate.yyloc));
        }
#line 5233 "src/backend/cypher_gram.c"
    break;

  case 236: /* list_comprehension: '[' expr IN expr '|' expr ']'  */
#line 2259 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_list_comprehension_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-6)].yystate.yyloc));
        }
#line 5241 "src/backend/cypher_gram.c"
    break;

  case 237: /* list_comprehension: '[' expr IN expr WHERE expr '|' expr ']'  */
#line 2263 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = build_list_comprehension_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-8)].yystate.yyloc));
        }
#line 5249 "src/backend/cypher_gram.c"
    break;

  case 238: /* expr_case: CASE expr expr_case_when_list expr_case_default END_P  */
#line 2270 "src/backend/cypher_gram.y"
        {
            CaseExpr *n;

            n = makeNode(CaseExpr);
            n->casetype = InvalidOid;
            n->arg = (Expr *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->args = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list);
            n->defresult = (Expr *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yyloc);
            ((*yyvalp).node) = (Node *) n;
        }
#line 5265 "src/backend/cypher_gram.c"
    break;

  case 239: /* expr_case: CASE expr_case_when_list expr_case_default END_P  */
#line 2282 "src/backend/cypher_gram.y"
        {
            CaseExpr *n;

            n = makeNode(CaseExpr);
            n->casetype = InvalidOid;
            n->args = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list);
            n->defresult = (Expr *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);
            ((*yyvalp).node) = (Node *) n;
        }
#line 5280 "src/backend/cypher_gram.c"
    break;

  case 240: /* expr_case_when_list: expr_case_when  */
#line 2296 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5288 "src/backend/cypher_gram.c"
    break;

  case 241: /* expr_case_when_list: expr_case_when_list expr_case_when  */
#line 2300 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5296 "src/backend/cypher_gram.c"
    break;

  case 242: /* expr_case_when: WHEN expr THEN expr  */
#line 2307 "src/backend/cypher_gram.y"
        {
            CaseWhen   *n;

            n = makeNode(CaseWhen);
            n->expr = (Expr *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->result = (Expr *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);
            ((*yyvalp).node) = (Node *) n;
        }
#line 5310 "src/backend/cypher_gram.c"
    break;

  case 243: /* expr_case_default: ELSE expr  */
#line 2320 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
        }
#line 5318 "src/backend/cypher_gram.c"
    break;

  case 244: /* expr_case_default: %empty  */
#line 2324 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 5326 "src/backend/cypher_gram.c"
    break;

  case 245: /* expr_var: var_name  */
#line 2331 "src/backend/cypher_gram.y"
        {
            ColumnRef *n;

            n = makeNode(ColumnRef);
            n->fields = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5340 "src/backend/cypher_gram.c"
    break;

  case 246: /* func_name: symbolic_name  */
#line 2347 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
        }
#line 5348 "src/backend/cypher_gram.c"
    break;

  case 247: /* func_name: safe_keywords '.' symbolic_name  */
#line 2357 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make2(makeString((char *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.keyword)), makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
        }
#line 5356 "src/backend/cypher_gram.c"
    break;

  case 249: /* var_name: symbolic_name  */
#line 2368 "src/backend/cypher_gram.y"
    {
        if (has_internal_default_prefix((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)))
        {
            ereport(ERROR,
                (errcode(ERRCODE_SYNTAX_ERROR),
                    errmsg("%s is only for internal use", AGE_DEFAULT_PREFIX),
                    ag_scanner_errposition((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc), scanner)));
        }
    }
#line 5370 "src/backend/cypher_gram.c"
    break;

  case 251: /* var_name_alias: safe_keywords  */
#line 2406 "src/backend/cypher_gram.y"
    {
        /* safe_keywords already returns a pnstrdup-allocated copy via
         * KEYWORD_STRDUP, so no further pstrdup is needed. Mirrors the
         * established pattern used by schema_name's reserved_keyword
         * branch. */
        ((*yyvalp).string) = (char *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword);
    }
#line 5382 "src/backend/cypher_gram.c"
    break;

  case 252: /* var_name_opt: %empty  */
#line 2417 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).string) = NULL;
        }
#line 5390 "src/backend/cypher_gram.c"
    break;

  case 258: /* schema_name: reserved_keyword  */
#line 2438 "src/backend/cypher_gram.y"
        {
            /* we don't need to copy it, as it already has been */
            ((*yyvalp).string) = (char *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword);
        }
#line 5399 "src/backend/cypher_gram.c"
    break;

  case 261: /* generic_type: type_name opt_type_modifiers  */
#line 2454 "src/backend/cypher_gram.y"
        {
            TypeName *typname;

            typname = makeTypeName((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.string));
            typname->typmods = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            typname->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *) typname;
        }
#line 5413 "src/backend/cypher_gram.c"
    break;

  case 262: /* opt_type_modifiers: '(' expr_list ')'  */
#line 2467 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
        }
#line 5421 "src/backend/cypher_gram.c"
    break;

  case 263: /* opt_type_modifiers: %empty  */
#line 2471 "src/backend/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 5429 "src/backend/cypher_gram.c"
    break;

  case 264: /* any_operator: all_op  */
#line 2481 "src/backend/cypher_gram.y"
            {
                ((*yyvalp).list) = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
            }
#line 5437 "src/backend/cypher_gram.c"
    break;

  case 265: /* any_operator: symbolic_name  */
#line 2485 "src/backend/cypher_gram.y"
            {
                ((*yyvalp).list) = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
            }
#line 5445 "src/backend/cypher_gram.c"
    break;

  case 266: /* any_operator: schema_name '.' any_operator  */
#line 2489 "src/backend/cypher_gram.y"
            {
                ((*yyvalp).list) = lcons(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list));
            }
#line 5453 "src/backend/cypher_gram.c"
    break;

  case 269: /* math_op: '+'  */
#line 2500 "src/backend/cypher_gram.y"
                                                                                { ((*yyvalp).string) = "+"; }
#line 5459 "src/backend/cypher_gram.c"
    break;

  case 270: /* math_op: '-'  */
#line 2501 "src/backend/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "-"; }
#line 5465 "src/backend/cypher_gram.c"
    break;

  case 271: /* math_op: '*'  */
#line 2502 "src/backend/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "*"; }
#line 5471 "src/backend/cypher_gram.c"
    break;

  case 272: /* math_op: '/'  */
#line 2503 "src/backend/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "/"; }
#line 5477 "src/backend/cypher_gram.c"
    break;

  case 273: /* math_op: '%'  */
#line 2504 "src/backend/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "%"; }
#line 5483 "src/backend/cypher_gram.c"
    break;

  case 274: /* math_op: '^'  */
#line 2505 "src/backend/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "^"; }
#line 5489 "src/backend/cypher_gram.c"
    break;

  case 275: /* math_op: '<'  */
#line 2506 "src/backend/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "<"; }
#line 5495 "src/backend/cypher_gram.c"
    break;

  case 276: /* math_op: '>'  */
#line 2507 "src/backend/cypher_gram.y"
                                                                        { ((*yyvalp).string) = ">"; }
#line 5501 "src/backend/cypher_gram.c"
    break;

  case 277: /* math_op: '='  */
#line 2508 "src/backend/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "="; }
#line 5507 "src/backend/cypher_gram.c"
    break;

  case 278: /* math_op: LT_EQ  */
#line 2509 "src/backend/cypher_gram.y"
                                                                { ((*yyvalp).string) = "<="; }
#line 5513 "src/backend/cypher_gram.c"
    break;

  case 279: /* math_op: GT_EQ  */
#line 2510 "src/backend/cypher_gram.y"
                                                            { ((*yyvalp).string) = ">="; }
#line 5519 "src/backend/cypher_gram.c"
    break;

  case 280: /* math_op: NOT_EQ  */
#line 2511 "src/backend/cypher_gram.y"
                                                                { ((*yyvalp).string) = "<>"; }
#line 5525 "src/backend/cypher_gram.c"
    break;

  case 281: /* qual_op: OP  */
#line 2516 "src/backend/cypher_gram.y"
            {
                ((*yyvalp).list) = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
            }
#line 5533 "src/backend/cypher_gram.c"
    break;

  case 282: /* qual_op: OPERATOR '(' any_operator ')'  */
#line 2520 "src/backend/cypher_gram.y"
            {
                ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            }
#line 5541 "src/backend/cypher_gram.c"
    break;

  case 283: /* safe_keywords: ALL  */
#line 2531 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5547 "src/backend/cypher_gram.c"
    break;

  case 284: /* safe_keywords: ANALYZE  */
#line 2532 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5553 "src/backend/cypher_gram.c"
    break;

  case 285: /* safe_keywords: AND  */
#line 2533 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5559 "src/backend/cypher_gram.c"
    break;

  case 286: /* safe_keywords: ANY_P  */
#line 2534 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5565 "src/backend/cypher_gram.c"
    break;

  case 287: /* safe_keywords: AS  */
#line 2535 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5571 "src/backend/cypher_gram.c"
    break;

  case 288: /* safe_keywords: ASC  */
#line 2536 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5577 "src/backend/cypher_gram.c"
    break;

  case 289: /* safe_keywords: ASCENDING  */
#line 2537 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5583 "src/backend/cypher_gram.c"
    break;

  case 290: /* safe_keywords: BY  */
#line 2538 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5589 "src/backend/cypher_gram.c"
    break;

  case 291: /* safe_keywords: CALL  */
#line 2539 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5595 "src/backend/cypher_gram.c"
    break;

  case 292: /* safe_keywords: CASE  */
#line 2540 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5601 "src/backend/cypher_gram.c"
    break;

  case 293: /* safe_keywords: COALESCE  */
#line 2541 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5607 "src/backend/cypher_gram.c"
    break;

  case 294: /* safe_keywords: CONTAINS  */
#line 2542 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5613 "src/backend/cypher_gram.c"
    break;

  case 295: /* safe_keywords: COUNT  */
#line 2543 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5619 "src/backend/cypher_gram.c"
    break;

  case 296: /* safe_keywords: CREATE  */
#line 2544 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5625 "src/backend/cypher_gram.c"
    break;

  case 297: /* safe_keywords: DELETE  */
#line 2545 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5631 "src/backend/cypher_gram.c"
    break;

  case 298: /* safe_keywords: DESC  */
#line 2546 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5637 "src/backend/cypher_gram.c"
    break;

  case 299: /* safe_keywords: DESCENDING  */
#line 2547 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5643 "src/backend/cypher_gram.c"
    break;

  case 300: /* safe_keywords: DETACH  */
#line 2548 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5649 "src/backend/cypher_gram.c"
    break;

  case 301: /* safe_keywords: DISTINCT  */
#line 2549 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5655 "src/backend/cypher_gram.c"
    break;

  case 302: /* safe_keywords: ELSE  */
#line 2550 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5661 "src/backend/cypher_gram.c"
    break;

  case 303: /* safe_keywords: ENDS  */
#line 2551 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5667 "src/backend/cypher_gram.c"
    break;

  case 304: /* safe_keywords: EXISTS  */
#line 2552 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5673 "src/backend/cypher_gram.c"
    break;

  case 305: /* safe_keywords: EXPLAIN  */
#line 2553 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5679 "src/backend/cypher_gram.c"
    break;

  case 306: /* safe_keywords: IN  */
#line 2554 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5685 "src/backend/cypher_gram.c"
    break;

  case 307: /* safe_keywords: IS  */
#line 2555 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5691 "src/backend/cypher_gram.c"
    break;

  case 308: /* safe_keywords: LIMIT  */
#line 2556 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5697 "src/backend/cypher_gram.c"
    break;

  case 309: /* safe_keywords: MATCH  */
#line 2557 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5703 "src/backend/cypher_gram.c"
    break;

  case 310: /* safe_keywords: MERGE  */
#line 2558 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5709 "src/backend/cypher_gram.c"
    break;

  case 311: /* safe_keywords: NONE  */
#line 2559 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5715 "src/backend/cypher_gram.c"
    break;

  case 312: /* safe_keywords: NOT  */
#line 2560 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5721 "src/backend/cypher_gram.c"
    break;

  case 313: /* safe_keywords: ON  */
#line 2561 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5727 "src/backend/cypher_gram.c"
    break;

  case 314: /* safe_keywords: OPERATOR  */
#line 2562 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5733 "src/backend/cypher_gram.c"
    break;

  case 315: /* safe_keywords: OPTIONAL  */
#line 2563 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5739 "src/backend/cypher_gram.c"
    break;

  case 316: /* safe_keywords: OR  */
#line 2564 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5745 "src/backend/cypher_gram.c"
    break;

  case 317: /* safe_keywords: ORDER  */
#line 2565 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5751 "src/backend/cypher_gram.c"
    break;

  case 318: /* safe_keywords: REDUCE  */
#line 2566 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5757 "src/backend/cypher_gram.c"
    break;

  case 319: /* safe_keywords: REMOVE  */
#line 2567 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5763 "src/backend/cypher_gram.c"
    break;

  case 320: /* safe_keywords: RETURN  */
#line 2568 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5769 "src/backend/cypher_gram.c"
    break;

  case 321: /* safe_keywords: SET  */
#line 2569 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5775 "src/backend/cypher_gram.c"
    break;

  case 322: /* safe_keywords: SINGLE  */
#line 2570 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5781 "src/backend/cypher_gram.c"
    break;

  case 323: /* safe_keywords: SKIP  */
#line 2571 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5787 "src/backend/cypher_gram.c"
    break;

  case 324: /* safe_keywords: STARTS  */
#line 2572 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5793 "src/backend/cypher_gram.c"
    break;

  case 325: /* safe_keywords: THEN  */
#line 2573 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5799 "src/backend/cypher_gram.c"
    break;

  case 326: /* safe_keywords: UNION  */
#line 2574 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5805 "src/backend/cypher_gram.c"
    break;

  case 327: /* safe_keywords: WHEN  */
#line 2575 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5811 "src/backend/cypher_gram.c"
    break;

  case 328: /* safe_keywords: VERBOSE  */
#line 2576 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5817 "src/backend/cypher_gram.c"
    break;

  case 329: /* safe_keywords: WHERE  */
#line 2577 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5823 "src/backend/cypher_gram.c"
    break;

  case 330: /* safe_keywords: WITH  */
#line 2578 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5829 "src/backend/cypher_gram.c"
    break;

  case 331: /* safe_keywords: XOR  */
#line 2579 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5835 "src/backend/cypher_gram.c"
    break;

  case 332: /* safe_keywords: YIELD  */
#line 2580 "src/backend/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5841 "src/backend/cypher_gram.c"
    break;

  case 333: /* conflicted_keywords: END_P  */
#line 2584 "src/backend/cypher_gram.y"
              { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5847 "src/backend/cypher_gram.c"
    break;

  case 334: /* conflicted_keywords: FALSE_P  */
#line 2585 "src/backend/cypher_gram.y"
              { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5853 "src/backend/cypher_gram.c"
    break;

  case 335: /* conflicted_keywords: NULL_P  */
#line 2586 "src/backend/cypher_gram.y"
              { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5859 "src/backend/cypher_gram.c"
    break;

  case 336: /* conflicted_keywords: TRUE_P  */
#line 2587 "src/backend/cypher_gram.y"
              { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5865 "src/backend/cypher_gram.c"
    break;


#line 5869 "src/backend/cypher_gram.c"

      default: break;
    }
  YY_SYMBOL_PRINT ("-> $$ =", yylhsNonterm (yyrule), yyvalp, yylocp);

  return yyok;
# undef yyerrok
# undef YYABORT
# undef YYACCEPT
# undef YYNOMEM
# undef YYERROR
# undef YYBACKUP
# undef yyclearin
# undef YYRECOVERING
}


static void
yyuserMerge (int yyn, YYSTYPE* yy0, YYSTYPE* yy1)
{
  YY_USE (yy0);
  YY_USE (yy1);

  switch (yyn)
    {

      default: break;
    }
}

                              /* Bison grammar-table manipulation.  */

/*-----------------------------------------------.
| Release the memory associated to this symbol.  |
`-----------------------------------------------*/

static void
yydestruct (const char *yymsg,
            yysymbol_kind_t yykind, YYSTYPE *yyvaluep, YYLTYPE *yylocationp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  YY_USE (yyvaluep);
  YY_USE (yylocationp);
  YY_USE (scanner);
  YY_USE (extra);
  if (!yymsg)
    yymsg = "Deleting";
  YY_SYMBOL_PRINT (yymsg, yykind, yyvaluep, yylocationp);

  YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
  YY_USE (yykind);
  YY_IGNORE_MAYBE_UNINITIALIZED_END
}

/** Number of symbols composing the right hand side of rule #RULE.  */
static inline int
yyrhsLength (yyRuleNum yyrule)
{
  return yyr2[yyrule];
}

static void
yydestroyGLRState (char const *yymsg, yyGLRState *yys, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  if (yys->yyresolved)
    yydestruct (yymsg, yy_accessing_symbol (yys->yylrState),
                &yys->yysemantics.yyval, &yys->yyloc, scanner, extra);
  else
    {
#if YYDEBUG
      if (yydebug)
        {
          if (yys->yysemantics.yyfirstVal)
            YY_FPRINTF ((stderr, "%s unresolved", yymsg));
          else
            YY_FPRINTF ((stderr, "%s incomplete", yymsg));
          YY_SYMBOL_PRINT ("", yy_accessing_symbol (yys->yylrState), YY_NULLPTR, &yys->yyloc);
        }
#endif

      if (yys->yysemantics.yyfirstVal)
        {
          yySemanticOption *yyoption = yys->yysemantics.yyfirstVal;
          yyGLRState *yyrh;
          int yyn;
          for (yyrh = yyoption->yystate, yyn = yyrhsLength (yyoption->yyrule);
               yyn > 0;
               yyrh = yyrh->yypred, yyn -= 1)
            yydestroyGLRState (yymsg, yyrh, scanner, extra);
        }
    }
}

#define yypact_value_is_default(Yyn) \
  ((Yyn) == YYPACT_NINF)

/** True iff LR state YYSTATE has only a default reduction (regardless
 *  of token).  */
static inline yybool
yyisDefaultedState (yy_state_t yystate)
{
  return yypact_value_is_default (yypact[yystate]);
}

/** The default reduction for YYSTATE, assuming it has one.  */
static inline yyRuleNum
yydefaultAction (yy_state_t yystate)
{
  return yydefact[yystate];
}

#define yytable_value_is_error(Yyn) \
  ((Yyn) == YYTABLE_NINF)

/** The action to take in YYSTATE on seeing YYTOKEN.
 *  Result R means
 *    R < 0:  Reduce on rule -R.
 *    R = 0:  Error.
 *    R > 0:  Shift to state R.
 *  Set *YYCONFLICTS to a pointer into yyconfl to a 0-terminated list
 *  of conflicting reductions.
 */
static inline int
yygetLRActions (yy_state_t yystate, yysymbol_kind_t yytoken, const short** yyconflicts)
{
  int yyindex = yypact[yystate] + yytoken;
  if (yytoken == YYSYMBOL_YYerror)
    {
      // This is the error token.
      *yyconflicts = yyconfl;
      return 0;
    }
  else if (yyisDefaultedState (yystate)
           || yyindex < 0 || YYLAST < yyindex || yycheck[yyindex] != yytoken)
    {
      *yyconflicts = yyconfl;
      return -yydefact[yystate];
    }
  else if (! yytable_value_is_error (yytable[yyindex]))
    {
      *yyconflicts = yyconfl + yyconflp[yyindex];
      return yytable[yyindex];
    }
  else
    {
      *yyconflicts = yyconfl + yyconflp[yyindex];
      return 0;
    }
}

/** Compute post-reduction state.
 * \param yystate   the current state
 * \param yysym     the nonterminal to push on the stack
 */
static inline yy_state_t
yyLRgotoState (yy_state_t yystate, yysymbol_kind_t yysym)
{
  int yyr = yypgoto[yysym - YYNTOKENS] + yystate;
  if (0 <= yyr && yyr <= YYLAST && yycheck[yyr] == yystate)
    return yytable[yyr];
  else
    return yydefgoto[yysym - YYNTOKENS];
}

static inline yybool
yyisShiftAction (int yyaction)
{
  return 0 < yyaction;
}

static inline yybool
yyisErrorAction (int yyaction)
{
  return yyaction == 0;
}

                                /* GLRStates */

/** Return a fresh GLRStackItem in YYSTACKP.  The item is an LR state
 *  if YYISSTATE, and otherwise a semantic option.  Callers should call
 *  YY_RESERVE_GLRSTACK afterwards to make sure there is sufficient
 *  headroom.  */

static inline yyGLRStackItem*
yynewGLRStackItem (yyGLRStack* yystackp, yybool yyisState)
{
  yyGLRStackItem* yynewItem = yystackp->yynextFree;
  yystackp->yyspaceLeft -= 1;
  yystackp->yynextFree += 1;
  yynewItem->yystate.yyisState = yyisState;
  return yynewItem;
}

/** Add a new semantic action that will execute the action for rule
 *  YYRULE on the semantic values in YYRHS to the list of
 *  alternative actions for YYSTATE.  Assumes that YYRHS comes from
 *  stack #YYK of *YYSTACKP. */
static void
yyaddDeferredAction (yyGLRStack* yystackp, YYPTRDIFF_T yyk, yyGLRState* yystate,
                     yyGLRState* yyrhs, yyRuleNum yyrule)
{
  yySemanticOption* yynewOption =
    &yynewGLRStackItem (yystackp, yyfalse)->yyoption;
  YY_ASSERT (!yynewOption->yyisState);
  yynewOption->yystate = yyrhs;
  yynewOption->yyrule = yyrule;
  if (yystackp->yytops.yylookaheadNeeds[yyk])
    {
      yynewOption->yyrawchar = yychar;
      yynewOption->yyval = yylval;
      yynewOption->yyloc = yylloc;
    }
  else
    yynewOption->yyrawchar = YYEMPTY;
  yynewOption->yynext = yystate->yysemantics.yyfirstVal;
  yystate->yysemantics.yyfirstVal = yynewOption;

  YY_RESERVE_GLRSTACK (yystackp);
}

                                /* GLRStacks */

/** Initialize YYSET to a singleton set containing an empty stack.  */
static yybool
yyinitStateSet (yyGLRStateSet* yyset)
{
  yyset->yysize = 1;
  yyset->yycapacity = 16;
  yyset->yystates
    = YY_CAST (yyGLRState**,
               YYMALLOC (YY_CAST (YYSIZE_T, yyset->yycapacity)
                         * sizeof yyset->yystates[0]));
  if (! yyset->yystates)
    return yyfalse;
  yyset->yystates[0] = YY_NULLPTR;
  yyset->yylookaheadNeeds
    = YY_CAST (yybool*,
               YYMALLOC (YY_CAST (YYSIZE_T, yyset->yycapacity)
                         * sizeof yyset->yylookaheadNeeds[0]));
  if (! yyset->yylookaheadNeeds)
    {
      YYFREE (yyset->yystates);
      return yyfalse;
    }
  memset (yyset->yylookaheadNeeds,
          0,
          YY_CAST (YYSIZE_T, yyset->yycapacity) * sizeof yyset->yylookaheadNeeds[0]);
  return yytrue;
}

static void yyfreeStateSet (yyGLRStateSet* yyset)
{
  YYFREE (yyset->yystates);
  YYFREE (yyset->yylookaheadNeeds);
}

/** Initialize *YYSTACKP to a single empty stack, with total maximum
 *  capacity for all stacks of YYSIZE.  */
static yybool
yyinitGLRStack (yyGLRStack* yystackp, YYPTRDIFF_T yysize)
{
  yystackp->yyerrState = 0;
  yynerrs = 0;
  yystackp->yyspaceLeft = yysize;
  yystackp->yyitems
    = YY_CAST (yyGLRStackItem*,
               YYMALLOC (YY_CAST (YYSIZE_T, yysize)
                         * sizeof yystackp->yynextFree[0]));
  if (!yystackp->yyitems)
    return yyfalse;
  yystackp->yynextFree = yystackp->yyitems;
  yystackp->yysplitPoint = YY_NULLPTR;
  yystackp->yylastDeleted = YY_NULLPTR;
  return yyinitStateSet (&yystackp->yytops);
}


#if YYSTACKEXPANDABLE
# define YYRELOC(YYFROMITEMS, YYTOITEMS, YYX, YYTYPE)                   \
  &((YYTOITEMS)                                                         \
    - ((YYFROMITEMS) - YY_REINTERPRET_CAST (yyGLRStackItem*, (YYX))))->YYTYPE

/** If *YYSTACKP is expandable, extend it.  WARNING: Pointers into the
    stack from outside should be considered invalid after this call.
    We always expand when there are 1 or fewer items left AFTER an
    allocation, so that we can avoid having external pointers exist
    across an allocation.  */
static void
yyexpandGLRStack (yyGLRStack* yystackp)
{
  yyGLRStackItem* yynewItems;
  yyGLRStackItem* yyp0, *yyp1;
  YYPTRDIFF_T yynewSize;
  YYPTRDIFF_T yyn;
  YYPTRDIFF_T yysize = yystackp->yynextFree - yystackp->yyitems;
  if (YYMAXDEPTH - YYHEADROOM < yysize)
    yyMemoryExhausted (yystackp);
  yynewSize = 2*yysize;
  if (YYMAXDEPTH < yynewSize)
    yynewSize = YYMAXDEPTH;
  yynewItems
    = YY_CAST (yyGLRStackItem*,
               YYMALLOC (YY_CAST (YYSIZE_T, yynewSize)
                         * sizeof yynewItems[0]));
  if (! yynewItems)
    yyMemoryExhausted (yystackp);
  for (yyp0 = yystackp->yyitems, yyp1 = yynewItems, yyn = yysize;
       0 < yyn;
       yyn -= 1, yyp0 += 1, yyp1 += 1)
    {
      *yyp1 = *yyp0;
      if (*YY_REINTERPRET_CAST (yybool *, yyp0))
        {
          yyGLRState* yys0 = &yyp0->yystate;
          yyGLRState* yys1 = &yyp1->yystate;
          if (yys0->yypred != YY_NULLPTR)
            yys1->yypred =
              YYRELOC (yyp0, yyp1, yys0->yypred, yystate);
          if (! yys0->yyresolved && yys0->yysemantics.yyfirstVal != YY_NULLPTR)
            yys1->yysemantics.yyfirstVal =
              YYRELOC (yyp0, yyp1, yys0->yysemantics.yyfirstVal, yyoption);
        }
      else
        {
          yySemanticOption* yyv0 = &yyp0->yyoption;
          yySemanticOption* yyv1 = &yyp1->yyoption;
          if (yyv0->yystate != YY_NULLPTR)
            yyv1->yystate = YYRELOC (yyp0, yyp1, yyv0->yystate, yystate);
          if (yyv0->yynext != YY_NULLPTR)
            yyv1->yynext = YYRELOC (yyp0, yyp1, yyv0->yynext, yyoption);
        }
    }
  if (yystackp->yysplitPoint != YY_NULLPTR)
    yystackp->yysplitPoint = YYRELOC (yystackp->yyitems, yynewItems,
                                      yystackp->yysplitPoint, yystate);

  for (yyn = 0; yyn < yystackp->yytops.yysize; yyn += 1)
    if (yystackp->yytops.yystates[yyn] != YY_NULLPTR)
      yystackp->yytops.yystates[yyn] =
        YYRELOC (yystackp->yyitems, yynewItems,
                 yystackp->yytops.yystates[yyn], yystate);
  YYFREE (yystackp->yyitems);
  yystackp->yyitems = yynewItems;
  yystackp->yynextFree = yynewItems + yysize;
  yystackp->yyspaceLeft = yynewSize - yysize;
}
#endif

static void
yyfreeGLRStack (yyGLRStack* yystackp)
{
  YYFREE (yystackp->yyitems);
  yyfreeStateSet (&yystackp->yytops);
}

/** Assuming that YYS is a GLRState somewhere on *YYSTACKP, update the
 *  splitpoint of *YYSTACKP, if needed, so that it is at least as deep as
 *  YYS.  */
static inline void
yyupdateSplit (yyGLRStack* yystackp, yyGLRState* yys)
{
  if (yystackp->yysplitPoint != YY_NULLPTR && yystackp->yysplitPoint > yys)
    yystackp->yysplitPoint = yys;
}

/** Invalidate stack #YYK in *YYSTACKP.  */
static inline void
yymarkStackDeleted (yyGLRStack* yystackp, YYPTRDIFF_T yyk)
{
  if (yystackp->yytops.yystates[yyk] != YY_NULLPTR)
    yystackp->yylastDeleted = yystackp->yytops.yystates[yyk];
  yystackp->yytops.yystates[yyk] = YY_NULLPTR;
}

/** Undelete the last stack in *YYSTACKP that was marked as deleted.  Can
    only be done once after a deletion, and only when all other stacks have
    been deleted.  */
static void
yyundeleteLastStack (yyGLRStack* yystackp)
{
  if (yystackp->yylastDeleted == YY_NULLPTR || yystackp->yytops.yysize != 0)
    return;
  yystackp->yytops.yystates[0] = yystackp->yylastDeleted;
  yystackp->yytops.yysize = 1;
  YY_DPRINTF ((stderr, "Restoring last deleted stack as stack #0.\n"));
  yystackp->yylastDeleted = YY_NULLPTR;
}

static inline void
yyremoveDeletes (yyGLRStack* yystackp)
{
  YYPTRDIFF_T yyi, yyj;
  yyi = yyj = 0;
  while (yyj < yystackp->yytops.yysize)
    {
      if (yystackp->yytops.yystates[yyi] == YY_NULLPTR)
        {
          if (yyi == yyj)
            YY_DPRINTF ((stderr, "Removing dead stacks.\n"));
          yystackp->yytops.yysize -= 1;
        }
      else
        {
          yystackp->yytops.yystates[yyj] = yystackp->yytops.yystates[yyi];
          /* In the current implementation, it's unnecessary to copy
             yystackp->yytops.yylookaheadNeeds[yyi] since, after
             yyremoveDeletes returns, the parser immediately either enters
             deterministic operation or shifts a token.  However, it doesn't
             hurt, and the code might evolve to need it.  */
          yystackp->yytops.yylookaheadNeeds[yyj] =
            yystackp->yytops.yylookaheadNeeds[yyi];
          if (yyj != yyi)
            YY_DPRINTF ((stderr, "Rename stack %ld -> %ld.\n",
                        YY_CAST (long, yyi), YY_CAST (long, yyj)));
          yyj += 1;
        }
      yyi += 1;
    }
}

/** Shift to a new state on stack #YYK of *YYSTACKP, corresponding to LR
 * state YYLRSTATE, at input position YYPOSN, with (resolved) semantic
 * value *YYVALP and source location *YYLOCP.  */
static inline void
yyglrShift (yyGLRStack* yystackp, YYPTRDIFF_T yyk, yy_state_t yylrState,
            YYPTRDIFF_T yyposn,
            YYSTYPE* yyvalp, YYLTYPE* yylocp)
{
  yyGLRState* yynewState = &yynewGLRStackItem (yystackp, yytrue)->yystate;

  yynewState->yylrState = yylrState;
  yynewState->yyposn = yyposn;
  yynewState->yyresolved = yytrue;
  yynewState->yypred = yystackp->yytops.yystates[yyk];
  yynewState->yysemantics.yyval = *yyvalp;
  yynewState->yyloc = *yylocp;
  yystackp->yytops.yystates[yyk] = yynewState;

  YY_RESERVE_GLRSTACK (yystackp);
}

/** Shift stack #YYK of *YYSTACKP, to a new state corresponding to LR
 *  state YYLRSTATE, at input position YYPOSN, with the (unresolved)
 *  semantic value of YYRHS under the action for YYRULE.  */
static inline void
yyglrShiftDefer (yyGLRStack* yystackp, YYPTRDIFF_T yyk, yy_state_t yylrState,
                 YYPTRDIFF_T yyposn, yyGLRState* yyrhs, yyRuleNum yyrule)
{
  yyGLRState* yynewState = &yynewGLRStackItem (yystackp, yytrue)->yystate;
  YY_ASSERT (yynewState->yyisState);

  yynewState->yylrState = yylrState;
  yynewState->yyposn = yyposn;
  yynewState->yyresolved = yyfalse;
  yynewState->yypred = yystackp->yytops.yystates[yyk];
  yynewState->yysemantics.yyfirstVal = YY_NULLPTR;
  yystackp->yytops.yystates[yyk] = yynewState;

  /* Invokes YY_RESERVE_GLRSTACK.  */
  yyaddDeferredAction (yystackp, yyk, yynewState, yyrhs, yyrule);
}

#if YYDEBUG

/*----------------------------------------------------------------------.
| Report that stack #YYK of *YYSTACKP is going to be reduced by YYRULE. |
`----------------------------------------------------------------------*/

static inline void
yy_reduce_print (yybool yynormal, yyGLRStackItem* yyvsp, YYPTRDIFF_T yyk,
                 yyRuleNum yyrule, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  int yynrhs = yyrhsLength (yyrule);
  int yylow = 1;
  int yyi;
  YY_FPRINTF ((stderr, "Reducing stack %ld by rule %d (line %d):\n",
               YY_CAST (long, yyk), yyrule - 1, yyrline[yyrule]));
  if (! yynormal)
    yyfillin (yyvsp, 1, -yynrhs);
  /* The symbols being reduced.  */
  for (yyi = 0; yyi < yynrhs; yyi++)
    {
      YY_FPRINTF ((stderr, "   $%d = ", yyi + 1));
      yy_symbol_print (stderr,
                       yy_accessing_symbol (yyvsp[yyi - yynrhs + 1].yystate.yylrState),
                       &yyvsp[yyi - yynrhs + 1].yystate.yysemantics.yyval,
                       &(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL ((yyi + 1) - (yynrhs))].yystate.yyloc)                       , scanner, extra);
      if (!yyvsp[yyi - yynrhs + 1].yystate.yyresolved)
        YY_FPRINTF ((stderr, " (unresolved)"));
      YY_FPRINTF ((stderr, "\n"));
    }
}
#endif

/** Pop the symbols consumed by reduction #YYRULE from the top of stack
 *  #YYK of *YYSTACKP, and perform the appropriate semantic action on their
 *  semantic values.  Assumes that all ambiguities in semantic values
 *  have been previously resolved.  Set *YYVALP to the resulting value,
 *  and *YYLOCP to the computed location (if any).  Return value is as
 *  for userAction.  */
static inline YYRESULTTAG
yydoAction (yyGLRStack* yystackp, YYPTRDIFF_T yyk, yyRuleNum yyrule,
            YYSTYPE* yyvalp, YYLTYPE *yylocp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  int yynrhs = yyrhsLength (yyrule);

  if (yystackp->yysplitPoint == YY_NULLPTR)
    {
      /* Standard special case: single stack.  */
      yyGLRStackItem* yyrhs
        = YY_REINTERPRET_CAST (yyGLRStackItem*, yystackp->yytops.yystates[yyk]);
      YY_ASSERT (yyk == 0);
      yystackp->yynextFree -= yynrhs;
      yystackp->yyspaceLeft += yynrhs;
      yystackp->yytops.yystates[0] = & yystackp->yynextFree[-1].yystate;
      return yyuserAction (yyrule, yynrhs, yyrhs, yystackp, yyk,
                           yyvalp, yylocp, scanner, extra);
    }
  else
    {
      yyGLRStackItem yyrhsVals[YYMAXRHS + YYMAXLEFT + 1];
      yyGLRState* yys = yyrhsVals[YYMAXRHS + YYMAXLEFT].yystate.yypred
        = yystackp->yytops.yystates[yyk];
      int yyi;
      if (yynrhs == 0)
        /* Set default location.  */
        yyrhsVals[YYMAXRHS + YYMAXLEFT - 1].yystate.yyloc = yys->yyloc;
      for (yyi = 0; yyi < yynrhs; yyi += 1)
        {
          yys = yys->yypred;
          YY_ASSERT (yys);
        }
      yyupdateSplit (yystackp, yys);
      yystackp->yytops.yystates[yyk] = yys;
      return yyuserAction (yyrule, yynrhs, yyrhsVals + YYMAXRHS + YYMAXLEFT - 1,
                           yystackp, yyk, yyvalp, yylocp, scanner, extra);
    }
}

/** Pop items off stack #YYK of *YYSTACKP according to grammar rule YYRULE,
 *  and push back on the resulting nonterminal symbol.  Perform the
 *  semantic action associated with YYRULE and store its value with the
 *  newly pushed state, if YYFORCEEVAL or if *YYSTACKP is currently
 *  unambiguous.  Otherwise, store the deferred semantic action with
 *  the new state.  If the new state would have an identical input
 *  position, LR state, and predecessor to an existing state on the stack,
 *  it is identified with that existing state, eliminating stack #YYK from
 *  *YYSTACKP.  In this case, the semantic value is
 *  added to the options for the existing state's semantic value.
 */
static inline YYRESULTTAG
yyglrReduce (yyGLRStack* yystackp, YYPTRDIFF_T yyk, yyRuleNum yyrule,
             yybool yyforceEval, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  YYPTRDIFF_T yyposn = yystackp->yytops.yystates[yyk]->yyposn;

  if (yyforceEval || yystackp->yysplitPoint == YY_NULLPTR)
    {
      YYSTYPE yyval;
      YYLTYPE yyloc;

      YYRESULTTAG yyflag = yydoAction (yystackp, yyk, yyrule, &yyval, &yyloc, scanner, extra);
      if (yyflag == yyerr && yystackp->yysplitPoint != YY_NULLPTR)
        YY_DPRINTF ((stderr,
                     "Parse on stack %ld rejected by rule %d (line %d).\n",
                     YY_CAST (long, yyk), yyrule - 1, yyrline[yyrule]));
      if (yyflag != yyok)
        return yyflag;
      yyglrShift (yystackp, yyk,
                  yyLRgotoState (yystackp->yytops.yystates[yyk]->yylrState,
                                 yylhsNonterm (yyrule)),
                  yyposn, &yyval, &yyloc);
    }
  else
    {
      YYPTRDIFF_T yyi;
      int yyn;
      yyGLRState* yys, *yys0 = yystackp->yytops.yystates[yyk];
      yy_state_t yynewLRState;

      for (yys = yystackp->yytops.yystates[yyk], yyn = yyrhsLength (yyrule);
           0 < yyn; yyn -= 1)
        {
          yys = yys->yypred;
          YY_ASSERT (yys);
        }
      yyupdateSplit (yystackp, yys);
      yynewLRState = yyLRgotoState (yys->yylrState, yylhsNonterm (yyrule));
      YY_DPRINTF ((stderr,
                   "Reduced stack %ld by rule %d (line %d); action deferred.  "
                   "Now in state %d.\n",
                   YY_CAST (long, yyk), yyrule - 1, yyrline[yyrule],
                   yynewLRState));
      for (yyi = 0; yyi < yystackp->yytops.yysize; yyi += 1)
        if (yyi != yyk && yystackp->yytops.yystates[yyi] != YY_NULLPTR)
          {
            yyGLRState *yysplit = yystackp->yysplitPoint;
            yyGLRState *yyp = yystackp->yytops.yystates[yyi];
            while (yyp != yys && yyp != yysplit && yyp->yyposn >= yyposn)
              {
                if (yyp->yylrState == yynewLRState && yyp->yypred == yys)
                  {
                    yyaddDeferredAction (yystackp, yyk, yyp, yys0, yyrule);
                    yymarkStackDeleted (yystackp, yyk);
                    YY_DPRINTF ((stderr, "Merging stack %ld into stack %ld.\n",
                                 YY_CAST (long, yyk), YY_CAST (long, yyi)));
                    return yyok;
                  }
                yyp = yyp->yypred;
              }
          }
      yystackp->yytops.yystates[yyk] = yys;
      yyglrShiftDefer (yystackp, yyk, yynewLRState, yyposn, yys0, yyrule);
    }
  return yyok;
}

static YYPTRDIFF_T
yysplitStack (yyGLRStack* yystackp, YYPTRDIFF_T yyk)
{
  if (yystackp->yysplitPoint == YY_NULLPTR)
    {
      YY_ASSERT (yyk == 0);
      yystackp->yysplitPoint = yystackp->yytops.yystates[yyk];
    }
  if (yystackp->yytops.yycapacity <= yystackp->yytops.yysize)
    {
      YYPTRDIFF_T state_size = YYSIZEOF (yystackp->yytops.yystates[0]);
      YYPTRDIFF_T half_max_capacity = YYSIZE_MAXIMUM / 2 / state_size;
      if (half_max_capacity < yystackp->yytops.yycapacity)
        yyMemoryExhausted (yystackp);
      yystackp->yytops.yycapacity *= 2;

      {
        yyGLRState** yynewStates
          = YY_CAST (yyGLRState**,
                     YYREALLOC (yystackp->yytops.yystates,
                                (YY_CAST (YYSIZE_T, yystackp->yytops.yycapacity)
                                 * sizeof yynewStates[0])));
        if (yynewStates == YY_NULLPTR)
          yyMemoryExhausted (yystackp);
        yystackp->yytops.yystates = yynewStates;
      }

      {
        yybool* yynewLookaheadNeeds
          = YY_CAST (yybool*,
                     YYREALLOC (yystackp->yytops.yylookaheadNeeds,
                                (YY_CAST (YYSIZE_T, yystackp->yytops.yycapacity)
                                 * sizeof yynewLookaheadNeeds[0])));
        if (yynewLookaheadNeeds == YY_NULLPTR)
          yyMemoryExhausted (yystackp);
        yystackp->yytops.yylookaheadNeeds = yynewLookaheadNeeds;
      }
    }
  yystackp->yytops.yystates[yystackp->yytops.yysize]
    = yystackp->yytops.yystates[yyk];
  yystackp->yytops.yylookaheadNeeds[yystackp->yytops.yysize]
    = yystackp->yytops.yylookaheadNeeds[yyk];
  yystackp->yytops.yysize += 1;
  return yystackp->yytops.yysize - 1;
}

/** True iff YYY0 and YYY1 represent identical options at the top level.
 *  That is, they represent the same rule applied to RHS symbols
 *  that produce the same terminal symbols.  */
static yybool
yyidenticalOptions (yySemanticOption* yyy0, yySemanticOption* yyy1)
{
  if (yyy0->yyrule == yyy1->yyrule)
    {
      yyGLRState *yys0, *yys1;
      int yyn;
      for (yys0 = yyy0->yystate, yys1 = yyy1->yystate,
           yyn = yyrhsLength (yyy0->yyrule);
           yyn > 0;
           yys0 = yys0->yypred, yys1 = yys1->yypred, yyn -= 1)
        if (yys0->yyposn != yys1->yyposn)
          return yyfalse;
      return yytrue;
    }
  else
    return yyfalse;
}

/** Assuming identicalOptions (YYY0,YYY1), destructively merge the
 *  alternative semantic values for the RHS-symbols of YYY1 and YYY0.  */
static void
yymergeOptionSets (yySemanticOption* yyy0, yySemanticOption* yyy1)
{
  yyGLRState *yys0, *yys1;
  int yyn;
  for (yys0 = yyy0->yystate, yys1 = yyy1->yystate,
       yyn = yyrhsLength (yyy0->yyrule);
       0 < yyn;
       yys0 = yys0->yypred, yys1 = yys1->yypred, yyn -= 1)
    {
      if (yys0 == yys1)
        break;
      else if (yys0->yyresolved)
        {
          yys1->yyresolved = yytrue;
          yys1->yysemantics.yyval = yys0->yysemantics.yyval;
        }
      else if (yys1->yyresolved)
        {
          yys0->yyresolved = yytrue;
          yys0->yysemantics.yyval = yys1->yysemantics.yyval;
        }
      else
        {
          yySemanticOption** yyz0p = &yys0->yysemantics.yyfirstVal;
          yySemanticOption* yyz1 = yys1->yysemantics.yyfirstVal;
          while (yytrue)
            {
              if (yyz1 == *yyz0p || yyz1 == YY_NULLPTR)
                break;
              else if (*yyz0p == YY_NULLPTR)
                {
                  *yyz0p = yyz1;
                  break;
                }
              else if (*yyz0p < yyz1)
                {
                  yySemanticOption* yyz = *yyz0p;
                  *yyz0p = yyz1;
                  yyz1 = yyz1->yynext;
                  (*yyz0p)->yynext = yyz;
                }
              yyz0p = &(*yyz0p)->yynext;
            }
          yys1->yysemantics.yyfirstVal = yys0->yysemantics.yyfirstVal;
        }
    }
}

/** Y0 and Y1 represent two possible actions to take in a given
 *  parsing state; return 0 if no combination is possible,
 *  1 if user-mergeable, 2 if Y0 is preferred, 3 if Y1 is preferred.  */
static int
yypreference (yySemanticOption* y0, yySemanticOption* y1)
{
  yyRuleNum r0 = y0->yyrule, r1 = y1->yyrule;
  int p0 = yydprec[r0], p1 = yydprec[r1];

  if (p0 == p1)
    {
      if (yymerger[r0] == 0 || yymerger[r0] != yymerger[r1])
        return 0;
      else
        return 1;
    }
  if (p0 == 0 || p1 == 0)
    return 0;
  if (p0 < p1)
    return 3;
  if (p1 < p0)
    return 2;
  return 0;
}

static YYRESULTTAG
yyresolveValue (yyGLRState* yys, yyGLRStack* yystackp, ag_scanner_t scanner, cypher_yy_extra *extra);


/** Resolve the previous YYN states starting at and including state YYS
 *  on *YYSTACKP. If result != yyok, some states may have been left
 *  unresolved possibly with empty semantic option chains.  Regardless
 *  of whether result = yyok, each state has been left with consistent
 *  data so that yydestroyGLRState can be invoked if necessary.  */
static YYRESULTTAG
yyresolveStates (yyGLRState* yys, int yyn,
                 yyGLRStack* yystackp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  if (0 < yyn)
    {
      YY_ASSERT (yys->yypred);
      YYCHK (yyresolveStates (yys->yypred, yyn-1, yystackp, scanner, extra));
      if (! yys->yyresolved)
        YYCHK (yyresolveValue (yys, yystackp, scanner, extra));
    }
  return yyok;
}

/** Resolve the states for the RHS of YYOPT on *YYSTACKP, perform its
 *  user action, and return the semantic value and location in *YYVALP
 *  and *YYLOCP.  Regardless of whether result = yyok, all RHS states
 *  have been destroyed (assuming the user action destroys all RHS
 *  semantic values if invoked).  */
static YYRESULTTAG
yyresolveAction (yySemanticOption* yyopt, yyGLRStack* yystackp,
                 YYSTYPE* yyvalp, YYLTYPE *yylocp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  yyGLRStackItem yyrhsVals[YYMAXRHS + YYMAXLEFT + 1];
  int yynrhs = yyrhsLength (yyopt->yyrule);
  YYRESULTTAG yyflag =
    yyresolveStates (yyopt->yystate, yynrhs, yystackp, scanner, extra);
  if (yyflag != yyok)
    {
      yyGLRState *yys;
      for (yys = yyopt->yystate; yynrhs > 0; yys = yys->yypred, yynrhs -= 1)
        yydestroyGLRState ("Cleanup: popping", yys, scanner, extra);
      return yyflag;
    }

  yyrhsVals[YYMAXRHS + YYMAXLEFT].yystate.yypred = yyopt->yystate;
  if (yynrhs == 0)
    /* Set default location.  */
    yyrhsVals[YYMAXRHS + YYMAXLEFT - 1].yystate.yyloc = yyopt->yystate->yyloc;
  {
    int yychar_current = yychar;
    YYSTYPE yylval_current = yylval;
    YYLTYPE yylloc_current = yylloc;
    yychar = yyopt->yyrawchar;
    yylval = yyopt->yyval;
    yylloc = yyopt->yyloc;
    yyflag = yyuserAction (yyopt->yyrule, yynrhs,
                           yyrhsVals + YYMAXRHS + YYMAXLEFT - 1,
                           yystackp, -1, yyvalp, yylocp, scanner, extra);
    yychar = yychar_current;
    yylval = yylval_current;
    yylloc = yylloc_current;
  }
  return yyflag;
}

#if YYDEBUG
static void
yyreportTree (yySemanticOption* yyx, int yyindent)
{
  int yynrhs = yyrhsLength (yyx->yyrule);
  int yyi;
  yyGLRState* yys;
  yyGLRState* yystates[1 + YYMAXRHS];
  yyGLRState yyleftmost_state;

  for (yyi = yynrhs, yys = yyx->yystate; 0 < yyi; yyi -= 1, yys = yys->yypred)
    yystates[yyi] = yys;
  if (yys == YY_NULLPTR)
    {
      yyleftmost_state.yyposn = 0;
      yystates[0] = &yyleftmost_state;
    }
  else
    yystates[0] = yys;

  if (yyx->yystate->yyposn < yys->yyposn + 1)
    YY_FPRINTF ((stderr, "%*s%s -> <Rule %d, empty>\n",
                 yyindent, "", yysymbol_name (yylhsNonterm (yyx->yyrule)),
                 yyx->yyrule - 1));
  else
    YY_FPRINTF ((stderr, "%*s%s -> <Rule %d, tokens %ld .. %ld>\n",
                 yyindent, "", yysymbol_name (yylhsNonterm (yyx->yyrule)),
                 yyx->yyrule - 1, YY_CAST (long, yys->yyposn + 1),
                 YY_CAST (long, yyx->yystate->yyposn)));
  for (yyi = 1; yyi <= yynrhs; yyi += 1)
    {
      if (yystates[yyi]->yyresolved)
        {
          if (yystates[yyi-1]->yyposn+1 > yystates[yyi]->yyposn)
            YY_FPRINTF ((stderr, "%*s%s <empty>\n", yyindent+2, "",
                         yysymbol_name (yy_accessing_symbol (yystates[yyi]->yylrState))));
          else
            YY_FPRINTF ((stderr, "%*s%s <tokens %ld .. %ld>\n", yyindent+2, "",
                         yysymbol_name (yy_accessing_symbol (yystates[yyi]->yylrState)),
                         YY_CAST (long, yystates[yyi-1]->yyposn + 1),
                         YY_CAST (long, yystates[yyi]->yyposn)));
        }
      else
        yyreportTree (yystates[yyi]->yysemantics.yyfirstVal, yyindent+2);
    }
}
#endif

static YYRESULTTAG
yyreportAmbiguity (yySemanticOption* yyx0,
                   yySemanticOption* yyx1, YYLTYPE *yylocp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  YY_USE (yyx0);
  YY_USE (yyx1);

#if YYDEBUG
  YY_FPRINTF ((stderr, "Ambiguity detected.\n"));
  YY_FPRINTF ((stderr, "Option 1,\n"));
  yyreportTree (yyx0, 2);
  YY_FPRINTF ((stderr, "\nOption 2,\n"));
  yyreportTree (yyx1, 2);
  YY_FPRINTF ((stderr, "\n"));
#endif

  yyerror (yylocp, scanner, extra, YY_("syntax is ambiguous"));
  return yyabort;
}

/** Resolve the locations for each of the YYN1 states in *YYSTACKP,
 *  ending at YYS1.  Has no effect on previously resolved states.
 *  The first semantic option of a state is always chosen.  */
static void
yyresolveLocations (yyGLRState *yys1, int yyn1,
                    yyGLRStack *yystackp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  if (0 < yyn1)
    {
      yyresolveLocations (yys1->yypred, yyn1 - 1, yystackp, scanner, extra);
      if (!yys1->yyresolved)
        {
          yyGLRStackItem yyrhsloc[1 + YYMAXRHS];
          int yynrhs;
          yySemanticOption *yyoption = yys1->yysemantics.yyfirstVal;
          YY_ASSERT (yyoption);
          yynrhs = yyrhsLength (yyoption->yyrule);
          if (0 < yynrhs)
            {
              yyGLRState *yys;
              int yyn;
              yyresolveLocations (yyoption->yystate, yynrhs,
                                  yystackp, scanner, extra);
              for (yys = yyoption->yystate, yyn = yynrhs;
                   yyn > 0;
                   yys = yys->yypred, yyn -= 1)
                yyrhsloc[yyn].yystate.yyloc = yys->yyloc;
            }
          else
            {
              /* Both yyresolveAction and yyresolveLocations traverse the GSS
                 in reverse rightmost order.  It is only necessary to invoke
                 yyresolveLocations on a subforest for which yyresolveAction
                 would have been invoked next had an ambiguity not been
                 detected.  Thus the location of the previous state (but not
                 necessarily the previous state itself) is guaranteed to be
                 resolved already.  */
              yyGLRState *yyprevious = yyoption->yystate;
              yyrhsloc[0].yystate.yyloc = yyprevious->yyloc;
            }
          YYLLOC_DEFAULT ((yys1->yyloc), yyrhsloc, yynrhs);
        }
    }
}

/** Resolve the ambiguity represented in state YYS in *YYSTACKP,
 *  perform the indicated actions, and set the semantic value of YYS.
 *  If result != yyok, the chain of semantic options in YYS has been
 *  cleared instead or it has been left unmodified except that
 *  redundant options may have been removed.  Regardless of whether
 *  result = yyok, YYS has been left with consistent data so that
 *  yydestroyGLRState can be invoked if necessary.  */
static YYRESULTTAG
yyresolveValue (yyGLRState* yys, yyGLRStack* yystackp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  yySemanticOption* yyoptionList = yys->yysemantics.yyfirstVal;
  yySemanticOption* yybest = yyoptionList;
  yySemanticOption** yypp;
  yybool yymerge = yyfalse;
  YYSTYPE yyval;
  YYRESULTTAG yyflag;
  YYLTYPE *yylocp = &yys->yyloc;

  for (yypp = &yyoptionList->yynext; *yypp != YY_NULLPTR; )
    {
      yySemanticOption* yyp = *yypp;

      if (yyidenticalOptions (yybest, yyp))
        {
          yymergeOptionSets (yybest, yyp);
          *yypp = yyp->yynext;
        }
      else
        {
          switch (yypreference (yybest, yyp))
            {
            case 0:
              yyresolveLocations (yys, 1, yystackp, scanner, extra);
              return yyreportAmbiguity (yybest, yyp, yylocp, scanner, extra);
              break;
            case 1:
              yymerge = yytrue;
              break;
            case 2:
              break;
            case 3:
              yybest = yyp;
              yymerge = yyfalse;
              break;
            default:
              /* This cannot happen so it is not worth a YY_ASSERT (yyfalse),
                 but some compilers complain if the default case is
                 omitted.  */
              break;
            }
          yypp = &yyp->yynext;
        }
    }

  if (yymerge)
    {
      yySemanticOption* yyp;
      int yyprec = yydprec[yybest->yyrule];
      yyflag = yyresolveAction (yybest, yystackp, &yyval, yylocp, scanner, extra);
      if (yyflag == yyok)
        for (yyp = yybest->yynext; yyp != YY_NULLPTR; yyp = yyp->yynext)
          {
            if (yyprec == yydprec[yyp->yyrule])
              {
                YYSTYPE yyval_other;
                YYLTYPE yydummy;
                yyflag = yyresolveAction (yyp, yystackp, &yyval_other, &yydummy, scanner, extra);
                if (yyflag != yyok)
                  {
                    yydestruct ("Cleanup: discarding incompletely merged value for",
                                yy_accessing_symbol (yys->yylrState),
                                &yyval, yylocp, scanner, extra);
                    break;
                  }
                yyuserMerge (yymerger[yyp->yyrule], &yyval, &yyval_other);
              }
          }
    }
  else
    yyflag = yyresolveAction (yybest, yystackp, &yyval, yylocp, scanner, extra);

  if (yyflag == yyok)
    {
      yys->yyresolved = yytrue;
      yys->yysemantics.yyval = yyval;
    }
  else
    yys->yysemantics.yyfirstVal = YY_NULLPTR;
  return yyflag;
}

static YYRESULTTAG
yyresolveStack (yyGLRStack* yystackp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  if (yystackp->yysplitPoint != YY_NULLPTR)
    {
      yyGLRState* yys;
      int yyn;

      for (yyn = 0, yys = yystackp->yytops.yystates[0];
           yys != yystackp->yysplitPoint;
           yys = yys->yypred, yyn += 1)
        continue;
      YYCHK (yyresolveStates (yystackp->yytops.yystates[0], yyn, yystackp
                             , scanner, extra));
    }
  return yyok;
}

/** Called when returning to deterministic operation to clean up the extra
 * stacks. */
static void
yycompressStack (yyGLRStack* yystackp)
{
  /* yyr is the state after the split point.  */
  yyGLRState *yyr;

  if (yystackp->yytops.yysize != 1 || yystackp->yysplitPoint == YY_NULLPTR)
    return;

  {
    yyGLRState *yyp, *yyq;
    for (yyp = yystackp->yytops.yystates[0], yyq = yyp->yypred, yyr = YY_NULLPTR;
         yyp != yystackp->yysplitPoint;
         yyr = yyp, yyp = yyq, yyq = yyp->yypred)
      yyp->yypred = yyr;
  }

  yystackp->yyspaceLeft += yystackp->yynextFree - yystackp->yyitems;
  yystackp->yynextFree = YY_REINTERPRET_CAST (yyGLRStackItem*, yystackp->yysplitPoint) + 1;
  yystackp->yyspaceLeft -= yystackp->yynextFree - yystackp->yyitems;
  yystackp->yysplitPoint = YY_NULLPTR;
  yystackp->yylastDeleted = YY_NULLPTR;

  while (yyr != YY_NULLPTR)
    {
      yystackp->yynextFree->yystate = *yyr;
      yyr = yyr->yypred;
      yystackp->yynextFree->yystate.yypred = &yystackp->yynextFree[-1].yystate;
      yystackp->yytops.yystates[0] = &yystackp->yynextFree->yystate;
      yystackp->yynextFree += 1;
      yystackp->yyspaceLeft -= 1;
    }
}

static YYRESULTTAG
yyprocessOneStack (yyGLRStack* yystackp, YYPTRDIFF_T yyk,
                   YYPTRDIFF_T yyposn, YYLTYPE *yylocp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  while (yystackp->yytops.yystates[yyk] != YY_NULLPTR)
    {
      yy_state_t yystate = yystackp->yytops.yystates[yyk]->yylrState;
      YY_DPRINTF ((stderr, "Stack %ld Entering state %d\n",
                   YY_CAST (long, yyk), yystate));

      YY_ASSERT (yystate != YYFINAL);

      if (yyisDefaultedState (yystate))
        {
          YYRESULTTAG yyflag;
          yyRuleNum yyrule = yydefaultAction (yystate);
          if (yyrule == 0)
            {
              YY_DPRINTF ((stderr, "Stack %ld dies.\n", YY_CAST (long, yyk)));
              yymarkStackDeleted (yystackp, yyk);
              return yyok;
            }
          yyflag = yyglrReduce (yystackp, yyk, yyrule, yyimmediate[yyrule], scanner, extra);
          if (yyflag == yyerr)
            {
              YY_DPRINTF ((stderr,
                           "Stack %ld dies "
                           "(predicate failure or explicit user error).\n",
                           YY_CAST (long, yyk)));
              yymarkStackDeleted (yystackp, yyk);
              return yyok;
            }
          if (yyflag != yyok)
            return yyflag;
        }
      else
        {
          yysymbol_kind_t yytoken = yygetToken (&yychar, yystackp, scanner, extra);
          const short* yyconflicts;
          const int yyaction = yygetLRActions (yystate, yytoken, &yyconflicts);
          yystackp->yytops.yylookaheadNeeds[yyk] = yytrue;

          for (/* nothing */; *yyconflicts; yyconflicts += 1)
            {
              YYRESULTTAG yyflag;
              YYPTRDIFF_T yynewStack = yysplitStack (yystackp, yyk);
              YY_DPRINTF ((stderr, "Splitting off stack %ld from %ld.\n",
                           YY_CAST (long, yynewStack), YY_CAST (long, yyk)));
              yyflag = yyglrReduce (yystackp, yynewStack,
                                    *yyconflicts,
                                    yyimmediate[*yyconflicts], scanner, extra);
              if (yyflag == yyok)
                YYCHK (yyprocessOneStack (yystackp, yynewStack,
                                          yyposn, yylocp, scanner, extra));
              else if (yyflag == yyerr)
                {
                  YY_DPRINTF ((stderr, "Stack %ld dies.\n", YY_CAST (long, yynewStack)));
                  yymarkStackDeleted (yystackp, yynewStack);
                }
              else
                return yyflag;
            }

          if (yyisShiftAction (yyaction))
            break;
          else if (yyisErrorAction (yyaction))
            {
              YY_DPRINTF ((stderr, "Stack %ld dies.\n", YY_CAST (long, yyk)));
              yymarkStackDeleted (yystackp, yyk);
              break;
            }
          else
            {
              YYRESULTTAG yyflag = yyglrReduce (yystackp, yyk, -yyaction,
                                                yyimmediate[-yyaction], scanner, extra);
              if (yyflag == yyerr)
                {
                  YY_DPRINTF ((stderr,
                               "Stack %ld dies "
                               "(predicate failure or explicit user error).\n",
                               YY_CAST (long, yyk)));
                  yymarkStackDeleted (yystackp, yyk);
                  break;
                }
              else if (yyflag != yyok)
                return yyflag;
            }
        }
    }
  return yyok;
}






static void
yyreportSyntaxError (yyGLRStack* yystackp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  if (yystackp->yyerrState != 0)
    return;
  yyerror (&yylloc, scanner, extra, YY_("syntax error"));
  yynerrs += 1;
}

/* Recover from a syntax error on *YYSTACKP, assuming that *YYSTACKP->YYTOKENP,
   yylval, and yylloc are the syntactic category, semantic value, and location
   of the lookahead.  */
static void
yyrecoverSyntaxError (yyGLRStack* yystackp, ag_scanner_t scanner, cypher_yy_extra *extra)
{
  if (yystackp->yyerrState == 3)
    /* We just shifted the error token and (perhaps) took some
       reductions.  Skip tokens until we can proceed.  */
    while (yytrue)
      {
        yysymbol_kind_t yytoken;
        int yyj;
        if (yychar == YYEOF)
          yyFail (yystackp, &yylloc, scanner, extra, YY_NULLPTR);
        if (yychar != YYEMPTY)
          {
            /* We throw away the lookahead, but the error range
               of the shifted error token must take it into account.  */
            yyGLRState *yys = yystackp->yytops.yystates[0];
            yyGLRStackItem yyerror_range[3];
            yyerror_range[1].yystate.yyloc = yys->yyloc;
            yyerror_range[2].yystate.yyloc = yylloc;
            YYLLOC_DEFAULT ((yys->yyloc), yyerror_range, 2);
            yytoken = YYTRANSLATE (yychar);
            yydestruct ("Error: discarding",
                        yytoken, &yylval, &yylloc, scanner, extra);
            yychar = YYEMPTY;
          }
        yytoken = yygetToken (&yychar, yystackp, scanner, extra);
        yyj = yypact[yystackp->yytops.yystates[0]->yylrState];
        if (yypact_value_is_default (yyj))
          return;
        yyj += yytoken;
        if (yyj < 0 || YYLAST < yyj || yycheck[yyj] != yytoken)
          {
            if (yydefact[yystackp->yytops.yystates[0]->yylrState] != 0)
              return;
          }
        else if (! yytable_value_is_error (yytable[yyj]))
          return;
      }

  /* Reduce to one stack.  */
  {
    YYPTRDIFF_T yyk;
    for (yyk = 0; yyk < yystackp->yytops.yysize; yyk += 1)
      if (yystackp->yytops.yystates[yyk] != YY_NULLPTR)
        break;
    if (yyk >= yystackp->yytops.yysize)
      yyFail (yystackp, &yylloc, scanner, extra, YY_NULLPTR);
    for (yyk += 1; yyk < yystackp->yytops.yysize; yyk += 1)
      yymarkStackDeleted (yystackp, yyk);
    yyremoveDeletes (yystackp);
    yycompressStack (yystackp);
  }

  /* Pop stack until we find a state that shifts the error token.  */
  yystackp->yyerrState = 3;
  while (yystackp->yytops.yystates[0] != YY_NULLPTR)
    {
      yyGLRState *yys = yystackp->yytops.yystates[0];
      int yyj = yypact[yys->yylrState];
      if (! yypact_value_is_default (yyj))
        {
          yyj += YYSYMBOL_YYerror;
          if (0 <= yyj && yyj <= YYLAST && yycheck[yyj] == YYSYMBOL_YYerror
              && yyisShiftAction (yytable[yyj]))
            {
              /* Shift the error token.  */
              int yyaction = yytable[yyj];
              /* First adjust its location.*/
              YYLTYPE yyerrloc;
              yystackp->yyerror_range[2].yystate.yyloc = yylloc;
              YYLLOC_DEFAULT (yyerrloc, (yystackp->yyerror_range), 2);
              YY_SYMBOL_PRINT ("Shifting", yy_accessing_symbol (yyaction),
                               &yylval, &yyerrloc);
              yyglrShift (yystackp, 0, yyaction,
                          yys->yyposn, &yylval, &yyerrloc);
              yys = yystackp->yytops.yystates[0];
              break;
            }
        }
      yystackp->yyerror_range[1].yystate.yyloc = yys->yyloc;
      if (yys->yypred != YY_NULLPTR)
        yydestroyGLRState ("Error: popping", yys, scanner, extra);
      yystackp->yytops.yystates[0] = yys->yypred;
      yystackp->yynextFree -= 1;
      yystackp->yyspaceLeft += 1;
    }
  if (yystackp->yytops.yystates[0] == YY_NULLPTR)
    yyFail (yystackp, &yylloc, scanner, extra, YY_NULLPTR);
}

#define YYCHK1(YYE)                             \
  do {                                          \
    switch (YYE) {                              \
    case yyok:     break;                       \
    case yyabort:  goto yyabortlab;             \
    case yyaccept: goto yyacceptlab;            \
    case yyerr:    goto yyuser_error;           \
    case yynomem:  goto yyexhaustedlab;         \
    default:       goto yybuglab;               \
    }                                           \
  } while (0)

/*----------.
| yyparse.  |
`----------*/

int
yyparse (ag_scanner_t scanner, cypher_yy_extra *extra)
{
  int yyresult;
  yyGLRStack yystack;
  yyGLRStack* const yystackp = &yystack;
  YYPTRDIFF_T yyposn;

  YY_DPRINTF ((stderr, "Starting parse\n"));

  yychar = YYEMPTY;
  yylval = yyval_default;
  yylloc = yyloc_default;

  if (! yyinitGLRStack (yystackp, YYINITDEPTH))
    goto yyexhaustedlab;
  switch (YYSETJMP (yystack.yyexception_buffer))
    {
    case 0: break;
    case 1: goto yyabortlab;
    case 2: goto yyexhaustedlab;
    default: goto yybuglab;
    }
  yyglrShift (&yystack, 0, 0, 0, &yylval, &yylloc);
  yyposn = 0;

  while (yytrue)
    {
      /* For efficiency, we have two loops, the first of which is
         specialized to deterministic operation (single stack, no
         potential ambiguity).  */
      /* Standard mode. */
      while (yytrue)
        {
          yy_state_t yystate = yystack.yytops.yystates[0]->yylrState;
          YY_DPRINTF ((stderr, "Entering state %d\n", yystate));
          if (yystate == YYFINAL)
            goto yyacceptlab;
          if (yyisDefaultedState (yystate))
            {
              yyRuleNum yyrule = yydefaultAction (yystate);
              if (yyrule == 0)
                {
                  yystack.yyerror_range[1].yystate.yyloc = yylloc;
                  yyreportSyntaxError (&yystack, scanner, extra);
                  goto yyuser_error;
                }
              YYCHK1 (yyglrReduce (&yystack, 0, yyrule, yytrue, scanner, extra));
            }
          else
            {
              yysymbol_kind_t yytoken = yygetToken (&yychar, yystackp, scanner, extra);
              const short* yyconflicts;
              int yyaction = yygetLRActions (yystate, yytoken, &yyconflicts);
              if (*yyconflicts)
                /* Enter nondeterministic mode.  */
                break;
              if (yyisShiftAction (yyaction))
                {
                  YY_SYMBOL_PRINT ("Shifting", yytoken, &yylval, &yylloc);
                  yychar = YYEMPTY;
                  yyposn += 1;
                  yyglrShift (&yystack, 0, yyaction, yyposn, &yylval, &yylloc);
                  if (0 < yystack.yyerrState)
                    yystack.yyerrState -= 1;
                }
              else if (yyisErrorAction (yyaction))
                {
                  yystack.yyerror_range[1].yystate.yyloc = yylloc;
                  /* Issue an error message unless the scanner already
                     did. */
                  if (yychar != YYerror)
                    yyreportSyntaxError (&yystack, scanner, extra);
                  goto yyuser_error;
                }
              else
                YYCHK1 (yyglrReduce (&yystack, 0, -yyaction, yytrue, scanner, extra));
            }
        }

      /* Nondeterministic mode. */
      while (yytrue)
        {
          yysymbol_kind_t yytoken_to_shift;
          YYPTRDIFF_T yys;

          for (yys = 0; yys < yystack.yytops.yysize; yys += 1)
            yystackp->yytops.yylookaheadNeeds[yys] = yychar != YYEMPTY;

          /* yyprocessOneStack returns one of three things:

              - An error flag.  If the caller is yyprocessOneStack, it
                immediately returns as well.  When the caller is finally
                yyparse, it jumps to an error label via YYCHK1.

              - yyok, but yyprocessOneStack has invoked yymarkStackDeleted
                (&yystack, yys), which sets the top state of yys to NULL.  Thus,
                yyparse's following invocation of yyremoveDeletes will remove
                the stack.

              - yyok, when ready to shift a token.

             Except in the first case, yyparse will invoke yyremoveDeletes and
             then shift the next token onto all remaining stacks.  This
             synchronization of the shift (that is, after all preceding
             reductions on all stacks) helps prevent double destructor calls
             on yylval in the event of memory exhaustion.  */

          for (yys = 0; yys < yystack.yytops.yysize; yys += 1)
            YYCHK1 (yyprocessOneStack (&yystack, yys, yyposn, &yylloc, scanner, extra));
          yyremoveDeletes (&yystack);
          if (yystack.yytops.yysize == 0)
            {
              yyundeleteLastStack (&yystack);
              if (yystack.yytops.yysize == 0)
                yyFail (&yystack, &yylloc, scanner, extra, YY_("syntax error"));
              YYCHK1 (yyresolveStack (&yystack, scanner, extra));
              YY_DPRINTF ((stderr, "Returning to deterministic operation.\n"));
              yystack.yyerror_range[1].yystate.yyloc = yylloc;
              yyreportSyntaxError (&yystack, scanner, extra);
              goto yyuser_error;
            }

          /* If any yyglrShift call fails, it will fail after shifting.  Thus,
             a copy of yylval will already be on stack 0 in the event of a
             failure in the following loop.  Thus, yychar is set to YYEMPTY
             before the loop to make sure the user destructor for yylval isn't
             called twice.  */
          yytoken_to_shift = YYTRANSLATE (yychar);
          yychar = YYEMPTY;
          yyposn += 1;
          for (yys = 0; yys < yystack.yytops.yysize; yys += 1)
            {
              yy_state_t yystate = yystack.yytops.yystates[yys]->yylrState;
              const short* yyconflicts;
              int yyaction = yygetLRActions (yystate, yytoken_to_shift,
                              &yyconflicts);
              /* Note that yyconflicts were handled by yyprocessOneStack.  */
              YY_DPRINTF ((stderr, "On stack %ld, ", YY_CAST (long, yys)));
              YY_SYMBOL_PRINT ("shifting", yytoken_to_shift, &yylval, &yylloc);
              yyglrShift (&yystack, yys, yyaction, yyposn,
                          &yylval, &yylloc);
              YY_DPRINTF ((stderr, "Stack %ld now in state %d\n",
                           YY_CAST (long, yys),
                           yystack.yytops.yystates[yys]->yylrState));
            }

          if (yystack.yytops.yysize == 1)
            {
              YYCHK1 (yyresolveStack (&yystack, scanner, extra));
              YY_DPRINTF ((stderr, "Returning to deterministic operation.\n"));
              yycompressStack (&yystack);
              break;
            }
        }
      continue;
    yyuser_error:
      yyrecoverSyntaxError (&yystack, scanner, extra);
      yyposn = yystack.yytops.yystates[0]->yyposn;
    }

 yyacceptlab:
  yyresult = 0;
  goto yyreturnlab;

 yybuglab:
  YY_ASSERT (yyfalse);
  goto yyabortlab;

 yyabortlab:
  yyresult = 1;
  goto yyreturnlab;

 yyexhaustedlab:
  yyerror (&yylloc, scanner, extra, YY_("memory exhausted"));
  yyresult = 2;
  goto yyreturnlab;

 yyreturnlab:
  if (yychar != YYEMPTY)
    yydestruct ("Cleanup: discarding lookahead",
                YYTRANSLATE (yychar), &yylval, &yylloc, scanner, extra);

  /* If the stack is well-formed, pop the stack until it is empty,
     destroying its entries as we go.  But free the stack regardless
     of whether it is well-formed.  */
  if (yystack.yyitems)
    {
      yyGLRState** yystates = yystack.yytops.yystates;
      if (yystates)
        {
          YYPTRDIFF_T yysize = yystack.yytops.yysize;
          YYPTRDIFF_T yyk;
          for (yyk = 0; yyk < yysize; yyk += 1)
            if (yystates[yyk])
              {
                while (yystates[yyk])
                  {
                    yyGLRState *yys = yystates[yyk];
                    yystack.yyerror_range[1].yystate.yyloc = yys->yyloc;
                    if (yys->yypred != YY_NULLPTR)
                      yydestroyGLRState ("Cleanup: popping", yys, scanner, extra);
                    yystates[yyk] = yys->yypred;
                    yystack.yynextFree -= 1;
                    yystack.yyspaceLeft += 1;
                  }
                break;
              }
        }
      yyfreeGLRStack (&yystack);
    }

  return yyresult;
}

/* DEBUGGING ONLY */
#if YYDEBUG
/* Print *YYS and its predecessors. */
static void
yy_yypstack (yyGLRState* yys)
{
  if (yys->yypred)
    {
      yy_yypstack (yys->yypred);
      YY_FPRINTF ((stderr, " -> "));
    }
  YY_FPRINTF ((stderr, "%d@%ld", yys->yylrState, YY_CAST (long, yys->yyposn)));
}

/* Print YYS (possibly NULL) and its predecessors. */
static void
yypstates (yyGLRState* yys)
{
  if (yys == YY_NULLPTR)
    YY_FPRINTF ((stderr, "<null>"));
  else
    yy_yypstack (yys);
  YY_FPRINTF ((stderr, "\n"));
}

/* Print the stack #YYK.  */
static void
yypstack (yyGLRStack* yystackp, YYPTRDIFF_T yyk)
{
  yypstates (yystackp->yytops.yystates[yyk]);
}

/* Print all the stacks.  */
static void
yypdumpstack (yyGLRStack* yystackp)
{
#define YYINDEX(YYX)                                                    \
  YY_CAST (long,                                                        \
           ((YYX)                                                       \
            ? YY_REINTERPRET_CAST (yyGLRStackItem*, (YYX)) - yystackp->yyitems \
            : -1))

  yyGLRStackItem* yyp;
  for (yyp = yystackp->yyitems; yyp < yystackp->yynextFree; yyp += 1)
    {
      YY_FPRINTF ((stderr, "%3ld. ",
                   YY_CAST (long, yyp - yystackp->yyitems)));
      if (*YY_REINTERPRET_CAST (yybool *, yyp))
        {
          YY_ASSERT (yyp->yystate.yyisState);
          YY_ASSERT (yyp->yyoption.yyisState);
          YY_FPRINTF ((stderr, "Res: %d, LR State: %d, posn: %ld, pred: %ld",
                       yyp->yystate.yyresolved, yyp->yystate.yylrState,
                       YY_CAST (long, yyp->yystate.yyposn),
                       YYINDEX (yyp->yystate.yypred)));
          if (! yyp->yystate.yyresolved)
            YY_FPRINTF ((stderr, ", firstVal: %ld",
                         YYINDEX (yyp->yystate.yysemantics.yyfirstVal)));
        }
      else
        {
          YY_ASSERT (!yyp->yystate.yyisState);
          YY_ASSERT (!yyp->yyoption.yyisState);
          YY_FPRINTF ((stderr, "Option. rule: %d, state: %ld, next: %ld",
                       yyp->yyoption.yyrule - 1,
                       YYINDEX (yyp->yyoption.yystate),
                       YYINDEX (yyp->yyoption.yynext)));
        }
      YY_FPRINTF ((stderr, "\n"));
    }

  YY_FPRINTF ((stderr, "Tops:"));
  {
    YYPTRDIFF_T yyi;
    for (yyi = 0; yyi < yystackp->yytops.yysize; yyi += 1)
      YY_FPRINTF ((stderr, "%ld: %ld; ", YY_CAST (long, yyi),
                   YYINDEX (yystackp->yytops.yystates[yyi])));
    YY_FPRINTF ((stderr, "\n"));
  }
#undef YYINDEX
}
#endif

#undef yylval
#undef yychar
#undef yynerrs
#undef yylloc

/* Substitute the variable and function names.  */
#define yyparse cypher_yyparse
#define yylex   cypher_yylex
#define yyerror cypher_yyerror
#define yylval  cypher_yylval
#define yychar  cypher_yychar
#define yydebug cypher_yydebug
#define yynerrs cypher_yynerrs
#define yylloc  cypher_yylloc


#line 2590 "src/backend/cypher_gram.y"


/*
 * logical operators
 */

static Node *make_or_expr(Node *lexpr, Node *rexpr, int location)
{
    /* flatten "a OR b OR c ..." to a single BoolExpr on sight */
    if (IsA(lexpr, BoolExpr))
    {
        BoolExpr *bexpr = (BoolExpr *)lexpr;

        if (bexpr->boolop == OR_EXPR)
        {
            bexpr->args = lappend(bexpr->args, rexpr);

            return (Node *)bexpr;
        }
    }

    return (Node *)makeBoolExpr(OR_EXPR, list_make2(lexpr, rexpr), location);
}

static Node *make_and_expr(Node *lexpr, Node *rexpr, int location)
{
    /* flatten "a AND b AND c ..." to a single BoolExpr on sight */
    if (IsA(lexpr, BoolExpr))
    {
        BoolExpr *bexpr = (BoolExpr *)lexpr;

        if (bexpr->boolop == AND_EXPR)
        {
            bexpr->args = lappend(bexpr->args, rexpr);

            return (Node *)bexpr;
        }
    }

    return (Node *)makeBoolExpr(AND_EXPR, list_make2(lexpr, rexpr), location);
}

static Node *make_xor_expr(Node *lexpr, Node *rexpr, int location)
{
    Expr *aorb;
    Expr *notaandb;

    /* XOR is (A OR B) AND (NOT (A AND B)) */
    aorb = makeBoolExpr(OR_EXPR, list_make2(lexpr, rexpr), location);

    notaandb = makeBoolExpr(AND_EXPR, list_make2(lexpr, rexpr), location);
    notaandb = makeBoolExpr(NOT_EXPR, list_make1(notaandb), location);

    return (Node *)makeBoolExpr(AND_EXPR, list_make2(aorb, notaandb), location);
}

static Node *make_not_expr(Node *expr, int location)
{
    return (Node *)makeBoolExpr(NOT_EXPR, list_make1(expr), location);
}

/*
 * chained expression comparison operators
 */

static Node *make_cypher_comparison_aexpr(A_Expr_Kind kind, char *name,
                 Node *lexpr, Node *rexpr, int location)
{
    cypher_comparison_aexpr *a = make_ag_node(cypher_comparison_aexpr);

    a->kind = kind;
    a->name = list_make1(makeString((char *) name));
    a->lexpr = lexpr;
    a->rexpr = rexpr;
    a->location = location;
    return (Node *)a;
}

static Node *make_cypher_comparison_boolexpr(BoolExprType boolop, List *args, int location)
{
    cypher_comparison_boolexpr *b = make_ag_node(cypher_comparison_boolexpr);

    b->boolop = boolop;
    b->args = args;
    b->location = location;
    return (Node *)b;
}

static Node *make_comparison_and_expr(Node *lexpr, Node *rexpr, int location)
{
    /* flatten "a AND b AND c ..." to a single BoolExpr on sight */
    if (is_ag_node(lexpr, cypher_comparison_boolexpr))
    {
        cypher_comparison_boolexpr *bexpr = (cypher_comparison_boolexpr *)lexpr;

        if (bexpr->boolop == AND_EXPR)
        {
            bexpr->args = lappend(bexpr->args, rexpr);

            return (Node *)bexpr;
        }
    }

    return (Node *)make_cypher_comparison_boolexpr(AND_EXPR, list_make2(lexpr, rexpr), location);
}

/*
 * arithmetic operators
 */

static Node *do_negate(Node *n, int location)
{
    if (IsA(n, A_Const))
    {
        A_Const *c = (A_Const *)n;

        /* report the constant's location as that of the '-' sign */
        c->location = location;

        if (c->val.ival.type == T_Integer)
        {
            c->val.ival.ival = -c->val.ival.ival;
            return n;
        }
        else if (c->val.fval.type == T_Float)
        {
            do_negate_float(&c->val.fval);
            return n;
        }
    }

    return (Node *)makeSimpleA_Expr(AEXPR_OP, "-", NULL, n, location);
}

static void do_negate_float(Float *v)
{
    char *oldval = NULL;

    Assert(v != NULL);
    Assert(IsA(v, Float));

    oldval = v->fval;

    if (*oldval == '+')
    {
        oldval++;
    }
    if (*oldval == '-')
    {
        v->fval = oldval+1;    /* just strip the '-' */
    }
    else
    {
        v->fval = psprintf("-%s", oldval);
    }
}

/*
 * indirection
 */

static Node *append_indirection(Node *expr, Node *selector)
{
    A_Indirection *indir;

    if (IsA(expr, A_Indirection))
    {
        indir = (A_Indirection *)expr;
        indir->indirection = lappend(indir->indirection, selector);

        return expr;
    }
    else
    {
        indir = makeNode(A_Indirection);
        indir->arg = expr;
        indir->indirection = list_make1(selector);

        return (Node *)indir;
    }
}

/*
 * literals
 */

static Node *make_int_const(int i, int location)
{
    A_Const *n = makeNode(A_Const);

    n->val.ival.type = T_Integer;
    n->val.ival.ival = i;
    n->location = location;

    return (Node *) n;
}

static Node *make_float_const(char *s, int location)
{
    A_Const *n = makeNode(A_Const);

    n->val.fval.type = T_Float;
    n->val.fval.fval = s;
    n->location = location;

    return (Node *) n;
}

static Node *make_string_const(char *s, int location)
{
    A_Const *n = makeNode(A_Const);

    n->val.sval.type = T_String;
    n->val.sval.sval = s;
    n->location = location;

    return (Node *) n;
}

static Node *make_bool_const(bool b, int location)
{
    A_Const *n = makeNode(A_Const);

    n->val.boolval.type = T_Boolean;
    n->val.boolval.boolval = b;
    n->location = location;

    return (Node *) n;
}

static Node *make_null_const(int location)
{
    A_Const *n = makeNode(A_Const);

    n->isnull = true;
    n->location = location;

    return (Node *) n;
}

/*
 * typecast
 */
static Node *make_typecast_expr(Node *expr, Node *typname, int location)
{
    cypher_typecast *node;

    node = make_ag_node(cypher_typecast);
    node->expr = expr;
    node->typname = (TypeName *) typname;
    node->location = location;

    return (Node *)node;
}

/*
 * functions
 */
static Node *make_function_expr(List *func_name, List *exprs, int location)
{
    FuncCall *fnode;

    /* AGE function names are unqualified. So, their list size = 1 */
    if (list_length(func_name) == 1)
    {
        List *funcname;
        char *name;

        /* get the name of the function */
        name = ((String*)linitial(func_name))->sval;

        /*
         * Check for openCypher functions that are directly mapped to PG
         * functions. We may want to find a better way to do this, as there
         * could be many.
         */
        if (pg_strcasecmp(name, "count") == 0)
        {
            funcname = SystemFuncName("count");

            /* build the function call */
            fnode = makeFuncCall(funcname, exprs, COERCE_SQL_SYNTAX, location);

            /* build the cast to wrap the function call to return agtype. */
            fnode = node_to_agtype((Node *)fnode, "integer", location);

            return (Node *)fnode;
        }
        else
        {
            /*
             * We don't qualify AGE functions here. This is done in the
             * transform layer and allows us to know which functions are ours.
             */
            funcname = func_name;

            /* build the function call */
            fnode = makeFuncCall(funcname, exprs, COERCE_SQL_SYNTAX, location);
        }
    }
    /* all other functions are passed as is */
    else
    {
        fnode = makeFuncCall(func_name, exprs, COERCE_SQL_SYNTAX, location);
    }

    /* return the node */
    return (Node *)fnode;
}

/*
 * function to make a function that has received a star-argument
 */
static Node *make_star_function_expr(List *func_name, List *exprs, int location)
{
    FuncCall *fnode;

    /* AGE function names are unqualified. So, their list size = 1 */
    if (list_length(func_name) == 1)
    {
        List *funcname;
        char *name;

        /* get the name of the function */
        name = ((String*)linitial(func_name))->sval;

        /*
         * Check for openCypher functions that are directly mapped to PG
         * functions. We may want to find a better way to do this, as there
         * could be many.
         */
        if (pg_strcasecmp(name, "count") == 0)
        {
            funcname = SystemFuncName("count");

            /* build the function call */
            fnode = makeFuncCall(funcname, exprs, COERCE_SQL_SYNTAX, location);
            fnode->agg_star = true;

            /* build the cast to wrap the function call to return agtype. */
            fnode = node_to_agtype((Node *)fnode, "integer", location);

            return (Node *)fnode;
        }
        else
        {
            /*
             * We don't qualify AGE functions here. This is done in the
             * transform layer and allows us to know which functions are ours.
             */
            funcname = func_name;

            /* build the function call */
            fnode = makeFuncCall(funcname, exprs, COERCE_SQL_SYNTAX, location);
        }
    }
    /* all other functions are passed as is */
    else
    {
        fnode = makeFuncCall(func_name, exprs, COERCE_SQL_SYNTAX, location);
    }

    /* return the node */
    fnode->agg_star = true;
    return (Node *)fnode;
}

/*
 * function to make a function that has received a distinct keyword
 */
static Node *make_distinct_function_expr(List *func_name, List *exprs, int location)
{
    FuncCall *fnode;

    /* AGE function names are unqualified. So, their list size = 1 */
    if (list_length(func_name) == 1)
    {
        List *funcname;
        char *name;

        /* get the name of the function */
        name = ((String*)linitial(func_name))->sval;

        /*
         * Check for openCypher functions that are directly mapped to PG
         * functions. We may want to find a better way to do this, as there
         * could be many.
         */
        if (pg_strcasecmp(name, "count") == 0)
        {
            funcname = SystemFuncName("count");

            /* build the function call */
            fnode = makeFuncCall(funcname, exprs, COERCE_SQL_SYNTAX, location);
            fnode->agg_order = NIL;
            fnode->agg_distinct = true;

            /* build the cast to wrap the function call to return agtype. */
            fnode = node_to_agtype((Node *)fnode, "integer", location);
            return (Node *)fnode;
        }
        else
        {
            /*
             * We don't qualify AGE functions here. This is done in the
             * transform layer and allows us to know which functions are ours.
             */
            funcname = func_name;

            /* build the function call */
            fnode = makeFuncCall(funcname, exprs, COERCE_SQL_SYNTAX, location);
        }
    }
    /* all other functions are passed as is */
    else
    {
        fnode = makeFuncCall(func_name, exprs, COERCE_SQL_SYNTAX, location);
    }

    /* return the node */
    fnode->agg_order = NIL;
    fnode->agg_distinct = true;
    return (Node *)fnode;
}

/*
 * helper function to wrap pg_function in the appropiate typecast function to
 * interface with AGE components
 */
static FuncCall *node_to_agtype(Node * fnode, char *type, int location)
{
    List *funcname = list_make1(makeString("ag_catalog"));

    if (pg_strcasecmp(type, "float") == 0)
    {
        funcname = lappend(funcname, makeString("float8_to_agtype"));
    }
    else if (pg_strcasecmp(type, "int") == 0 ||
             pg_strcasecmp(type, "integer") == 0)
    {
        funcname = lappend(funcname, makeString("int8_to_agtype"));
    }
    else if (pg_strcasecmp(type, "bool") == 0 ||
             pg_strcasecmp(type, "boolean") == 0)
    {
        funcname = lappend(funcname, makeString("bool_to_agtype"));
    }
    else if (pg_strcasecmp(type, "agtype[]") == 0)
    {
        funcname = lappend(funcname, makeString("agtype_array_to_agtype"));
    }
    else
    {
        ereport(ERROR,
            (errmsg_internal("type \'%s\' not supported by AGE functions",
                             type)));
    }

    return makeFuncCall(funcname, list_make1(fnode), COERCE_EXPLICIT_CAST, location);
}

/* function to create a unique name given a prefix */
static char *create_unique_name(char *prefix_name)
{
    char *name = NULL;
    char *prefix = NULL;
    uint nlen = 0;
    unsigned long unique_number = 0;

    /* get a unique number */
    unique_number = get_a_unique_number();

    /* was a valid prefix supplied */
    if (prefix_name == NULL || strlen(prefix_name) <= 0)
    {
        prefix = pnstrdup(UNIQUE_NAME_NULL_PREFIX,
                          strlen(UNIQUE_NAME_NULL_PREFIX));
    }
    else
    {
        prefix = prefix_name;
    }

    /* get the length of the combined string */
    nlen = snprintf(NULL, 0, "%s_%lu", prefix, unique_number);

    /* allocate the space */
    name = palloc0(nlen + 1);

    /* create the name */
    snprintf(name, nlen + 1, "%s_%lu", prefix, unique_number);

    /* if we created the prefix, we need to free it */
    if (prefix_name == NULL || strlen(prefix_name) <= 0)
    {
        pfree_if_not_null(prefix);
    }

    return name;
}

/* function to check if given string has internal alias as prefix */
static bool has_internal_default_prefix(char *str)
{
    return strncmp(AGE_DEFAULT_PREFIX, str, strlen(AGE_DEFAULT_PREFIX)) == 0;
}

/* function to return a unique unsigned long number */
static unsigned long get_a_unique_number(void)
{
    /* STATIC VARIABLE unique_counter for number uniqueness */
    static unsigned long unique_counter = 0;

    return unique_counter++;
}

/*set operation function node to make a set op node*/
static Node *make_set_op(SetOperation op, bool all_or_distinct, List *larg,
                         List *rarg)
{
    cypher_return *n = make_ag_node(cypher_return);

    n->op = op;
    n->all_or_distinct = all_or_distinct;
    n->larg = (List *) larg;
    n->rarg = (List *) rarg;
    return (Node *) n;
}

/*set operation function node to make a returnless set op node for subqueries*/
static Node *make_subquery_returnless_set_op(SetOperation op, bool all_or_distinct, List *larg,
                         List *rarg)
{
    cypher_return *n = make_ag_node(cypher_return);

    n->op = op;
    n->all_or_distinct = all_or_distinct;
    n->returnless_union = true;
    n->larg = (List *) larg;
    n->rarg = (List *) rarg;
    return (Node *) n;
}

/* check if A_Expr is a comparison expression */
static bool is_A_Expr_a_comparison_operation(cypher_comparison_aexpr *a)
{
    String *v = NULL;
    char *opr_name = NULL;

    /* we don't support qualified comparison operators */
    if (list_length(a->name) != 1)
    {
        ereport(ERROR,
                (errcode(ERRCODE_SYNTAX_ERROR),
                 errmsg("qualified comparison operator names are not permitted")));
    }

    /* get the value and verify that it is a string */
    v = linitial(a->name);
    Assert(v->type == T_String);

    /* get the string value */
    opr_name = v->sval;

    /* verify it is a comparison operation */
    if (strcmp(opr_name, "<") == 0)
    {
        return true;
    }
    if (strcmp(opr_name, ">") == 0)
    {
        return true;
    }
    if (strcmp(opr_name, "<=") == 0)
    {
        return true;
    }
    if (strcmp(opr_name, "=>") == 0)
    {
        return true;
    }
    if (strcmp(opr_name, "=") == 0)
    {
        return true;
    }
    if (strcmp(opr_name, "<>") == 0)
    {
        return true;
    }

    return false;
}

/*
 * Helper function to build the comparison operator expression. It will also
 * build a chained comparison operator expression if it detects a chained
 * comparison.
 */
static Node *build_comparison_expression(Node *left_grammar_node,
                                         Node *right_grammar_node,
                                         char *opr_name, int location)
{
    Node *result_expr = NULL;

    Assert(left_grammar_node != NULL);
    Assert(right_grammar_node != NULL);
    Assert(opr_name != NULL);

    /*
     * Case 1:
     *    If the left expression is an A_Expr and it is also a
     *    comparison, then this is part of a chained comparison. In this
     *    specific case, the second chained element.
     */
    if (is_ag_node(left_grammar_node, cypher_comparison_aexpr) &&
        is_A_Expr_a_comparison_operation((cypher_comparison_aexpr *)left_grammar_node))
    {
        cypher_comparison_aexpr *aexpr = NULL;
        Node *lexpr = NULL;
        Node *n = NULL;

        /* get the A_Expr on the left side */
        aexpr = (cypher_comparison_aexpr *)left_grammar_node;
        /* get its rexpr which will be our lexpr */
        lexpr = aexpr->rexpr;
        /* build our comparison operator */
        n = (Node *)make_cypher_comparison_aexpr(AEXPR_OP, opr_name, lexpr,
                                     right_grammar_node, location);

        /* now add it (AND) to the other comparison */
        result_expr = make_comparison_and_expr(left_grammar_node, n, location);
    }

    /*
     * Case 2:
     *    If the left expression is a boolean AND and its right most
     *    expression is an A_Expr and a comparison, then this is part of
     *    a chained comparison. In this specific case, the third and
     *    beyond chained element.
     */
    else if (is_ag_node(left_grammar_node, cypher_comparison_boolexpr) &&
        ((cypher_comparison_boolexpr*)left_grammar_node)->boolop == AND_EXPR)
    {
        cypher_comparison_boolexpr *bexpr = NULL;
        Node *last = NULL;

        /* cast the left to a boolean */
        bexpr = (cypher_comparison_boolexpr *)left_grammar_node;
        /* extract the last node - ANDs are chained in a flat list */
        last = llast(bexpr->args);

        /* is the last node an A_Expr and a comparison operator */
        if (is_ag_node(last, cypher_comparison_aexpr) &&
            is_A_Expr_a_comparison_operation((cypher_comparison_aexpr *)last))
        {
            cypher_comparison_aexpr *aexpr = NULL;
            Node *lexpr = NULL;
            Node *n = NULL;

            /* get the last expressions right expression */
            aexpr = (cypher_comparison_aexpr *) last;
            lexpr = aexpr->rexpr;
            /* make our comparison operator */
            n = (Node *)make_cypher_comparison_aexpr(AEXPR_OP, opr_name, lexpr,
                                         right_grammar_node, location);

            /* now add it (AND) to the other comparisons */
            result_expr = make_comparison_and_expr(left_grammar_node, n, location);
        }
    }


    /*
     * Case 3:
     *    The left expression isn't a chained comparison. So, treat
     *    it as a regular comparison expression. This is usually an initial
     *    comparison expression.
     */
    else if (result_expr == NULL)
    {
        result_expr = (Node *)make_cypher_comparison_aexpr(AEXPR_OP, opr_name,
                                               left_grammar_node,
                                               right_grammar_node, location);
    }

    return result_expr;
}

static cypher_relationship *build_VLE_relation(List *left_arg,
                                               cypher_relationship *cr,
                                               Node *right_arg,
                                               int left_arg_location,
                                               int cr_location)
{
    ColumnRef *cref = NULL;
    A_Indices *ai = NULL;
    List *args = NIL;
    List *eargs = NIL;
    List *fname = NIL;
    cypher_node *cnl = NULL;
    cypher_node *cnr = NULL;
    Node *node = NULL;
    int length = 0;
    unsigned long unique_number = 0;
    int location = 0;

    /* get a unique number to identify this VLE node */
    unique_number = get_a_unique_number();

    /* get the location */
    location = cr->location;

    /* get the left and right cypher_nodes */
    cnl = (cypher_node*)llast(left_arg);
    cnr = (cypher_node*)right_arg;

    /* get the length of the left path */
    length = list_length(left_arg);

    /*
     * If the left name is NULL and the left path is greater than 1
     * If the left name is NULL and the left label is not NULL
     * If the left name is NULL and the left props is not NULL
     * If the left name is NULL and the right name is not NULL
     * If the left name is NULL and the right label is not NULL
     * If the left name is NULL and the right props is not NULL
     * we need to create a variable name for the left node.
     */
    if ((cnl->name == NULL && length > 1) ||
        (cnl->name == NULL && cnl->label != NULL) ||
        (cnl->name == NULL && cnl->props != NULL) ||
        (cnl->name == NULL && cnr->name != NULL) ||
        (cnl->name == NULL && cnr->label != NULL) ||
        (cnl->name == NULL && cnr->props != NULL))
    {
        cnl->name = create_unique_name(AGE_DEFAULT_PREFIX"vle_function_start_var");
    }

    /* add in the start vertex as a ColumnRef if necessary */
    if (cnl->name != NULL)
    {
        cref = makeNode(ColumnRef);
        cref->fields = list_make2(makeString(cnl->name), makeString("id"));
        cref->location = left_arg_location;
        args = lappend(args, cref);
    }
    /*
     * If there aren't any variables in the VLE path, we can use
     * the FROM_ALL algorithm.
     */
    else
    {
        args = lappend(args, make_null_const(-1));
    }

    /*
     * Create a variable name for the end vertex if we have a label
     * name or props but we don't have a variable name.
     *
     * For example: ()-[*]-(:label) or ()-[*]-({name: "John"})
     *
     * We need this so the addition of match_vle_terminal_edge is
     * done in the transform phase.
     */
    if (cnr->name == NULL &&
        (cnr->label != NULL || cnr->props != NULL))
    {
        cnr->name = create_unique_name(AGE_DEFAULT_PREFIX"vle_function_end_var");
    }
    /*
     * We need a NULL for the target vertex in the VLE match to
     * force the dfs_find_a_path_from algorithm. However, for now,
     * the default will be to only do that when a target isn't
     * supplied.
     *
     * TODO: We will likely want to force it to use
     * dfs_find_a_path_from.
     */
    if (cnl->name == NULL && cnr->name != NULL)
    {
        cref = makeNode(ColumnRef);
        cref->fields = list_make2(makeString(cnr->name), makeString("id"));
        cref->location = left_arg_location;
        args = lappend(args, cref);
    }
    else
    {
        args = lappend(args, make_null_const(-1));
    }

    /* build the required edge arguments */
    if (cr->label == NULL)
    {
        eargs = lappend(eargs, make_null_const(location));
    }
    else
    {
        eargs = lappend(eargs, make_string_const(cr->label, location));
    }
    if (cr->props == NULL)
    {
        eargs = lappend(eargs, make_null_const(location));
    }
    else
    {
        eargs = lappend(eargs, cr->props);
    }
    /* build the edge function name (schema.funcname) */
    fname = list_make2(makeString("ag_catalog"),
                       makeString("age_build_vle_match_edge"));
    /* build the edge function node */
    node = make_function_expr(fname, eargs, location);
    /* add in the edge*/
    args = lappend(args, node);
    /* add in the lidx and uidx range as Const */
    ai = (A_Indices*)cr->varlen;
    if (ai == NULL || ai->lidx == NULL)
    {
        args = lappend(args, make_null_const(location));
    }
    else
    {
        args = lappend(args, ai->lidx);
    }
    if (ai == NULL || ai->uidx == NULL)
    {
        args = lappend(args, make_null_const(location));
    }
    else
    {
        args = lappend(args, ai->uidx);
    }
    /* add in the direction as Const */
    args = lappend(args, make_int_const(cr->dir, cr_location));

    /* add in the unique number used to identify this VLE node */
    args = lappend(args, make_int_const(unique_number, -1));

    /* build the VLE function node */
    cr->varlen = make_function_expr(list_make1(makeString("vle")), args,
                                    cr_location);
    /* return the VLE relation node */
    return cr;
}

/*
 * Extract and validate the iterator variable name from a ColumnRef node.
 * Used by predicate functions (all/any/none/single) which share the
 * "variable IN list" syntax with list comprehensions.
 */
static char *extract_iter_variable_name(Node *var)
{
    ColumnRef *cref;
    String *val;

    if (!IsA(var, ColumnRef))
    {
        ereport(ERROR,
                (errcode(ERRCODE_SYNTAX_ERROR),
                 errmsg("syntax error at or near IN")));
    }

    cref = (ColumnRef *)var;

    /* The iterator must be a simple unqualified name (single field) */
    if (list_length(cref->fields) != 1)
    {
        ereport(ERROR,
                (errcode(ERRCODE_SYNTAX_ERROR),
                 errmsg("qualified name not allowed as iterator variable")));
    }

    val = linitial(cref->fields);
    if (!IsA(val, String))
    {
        ereport(ERROR,
                (errcode(ERRCODE_SYNTAX_ERROR),
                 errmsg("invalid iterator variable name")));
    }

    return val->sval;
}

/* helper function to build a list_comprehension grammar node */
static Node *build_list_comprehension_node(Node *var, Node *expr,
                                           Node *where, Node *mapping_expr,
                                           int location)
{
    SubLink *sub;
    ColumnRef *cref;
    char *varname;
    cypher_list_comprehension *list_comp = NULL;

    /*
     * Reuse the shared iterator-name helper so list comprehensions and
     * predicate functions (all/any/none/single) validate `var IN list`
     * the same way — in particular, qualified ColumnRefs like `x.y` are
     * rejected rather than silently treated as iterator `x`.
     */
    varname = extract_iter_variable_name(var);
    cref = (ColumnRef *) var;

    /* build the list comprehension node */
    list_comp = make_ag_node(cypher_list_comprehension);
    list_comp->varname = varname;
    list_comp->expr = expr;
    list_comp->where = where;
    list_comp->mapping_expr = (mapping_expr != NULL) ? mapping_expr :
                                                       (Node *) cref;

    /*
     * Build an ARRAY sublink and attach list_comp as sub-select,
     * it will be transformed in to query tree by us and reattached for
     * pg to process.
     */
    sub = makeNode(SubLink);
    sub->subLinkType = ARRAY_SUBLINK;
    sub->subLinkId = 0;
    sub->testexpr = NULL;
    sub->subselect = (Node *)list_comp;
    sub->location = location;

    return (Node *) node_to_agtype((Node *)sub, "agtype[]", location);
}

/*
 * Helper function to build a predicate function grammar node.
 *
 * Predicate functions follow the openCypher syntax:
 *   all(x IN list WHERE predicate)
 *   any(x IN list WHERE predicate)
 *   none(x IN list WHERE predicate)
 *   single(x IN list WHERE predicate)
 *
 * All four use EXPR_SUBLINK (scalar subquery). The transform layer
 * generates aggregate-based queries that preserve three-valued NULL
 * semantics: bool_or + CASE for all/any/none, and a CASE built on
 * count(*) FILTER for single().
 */
static Node *build_predicate_function_node(cypher_predicate_function_kind kind,
                                           Node *var, Node *expr,
                                           Node *where, int location)
{
    SubLink *sub;
    cypher_predicate_function *pred_func = NULL;
    Node *result;

    /* build the predicate function node */
    pred_func = make_ag_node(cypher_predicate_function);
    pred_func->kind = kind;
    pred_func->varname = extract_iter_variable_name(var);
    pred_func->expr = expr;
    pred_func->where = where;

    /*
     * Wrap the predicate function in a SubLink. PostgreSQL's SubLink is
     * reused here as the carrier for our custom subquery node -- the
     * predicate function node is stored as the subselect and will be
     * transformed into a real Query by transform_cypher_predicate_function()
     * in cypher_clause.c.
     *
     * All predicate functions now use EXPR_SUBLINK: the transform layer
     * generates aggregate-based queries that return a scalar boolean
     * (for all/any/none) or integer (for single).
     *
     * The transform layer also wraps the result with a NULL-list guard
     * (CASE WHEN list IS NULL THEN NULL ELSE <result> END) to ensure
     * all four functions return NULL when the input list is NULL.
     */
    sub = makeNode(SubLink);
    sub->subLinkId = 0;
    sub->testexpr = NULL;
    sub->operName = NIL;
    sub->subselect = (Node *) pred_func;
    sub->location = location;
    sub->subLinkType = EXPR_SUBLINK;

    /*
     * The subquery returns a boolean directly from the CASE+bool_or()
     * aggregate expression (count(*) FILTER for single()).
     */
    result = (Node *) node_to_agtype((Node *) sub, "boolean", location);

    /*
     * NULL-list guard: CASE WHEN expr IS NULL THEN NULL ELSE result END
     *
     * Without this, unnest(NULL) produces zero rows, causing all/any/none
     * to accidentally return NULL (via bool_or over empty input) and
     * single to return false (count(*) = 0).  Cypher semantics require
     * all four to return NULL when the input list is NULL.
     *
     * The expr pointer is shared with pred_func->expr.  This is safe
     * because AGE's expression transformer (transform_cypher_expr_recurse)
     * creates new nodes rather than modifying the parse tree in-place,
     * so the two references are transformed independently.
     */
    {
        NullTest *null_test = makeNode(NullTest);
        CaseWhen *case_when = makeNode(CaseWhen);
        CaseExpr *guard = makeNode(CaseExpr);

        null_test->arg = (Expr *) expr;
        null_test->nulltesttype = IS_NULL;
        null_test->argisrow = false;
        null_test->location = location;

        case_when->expr = (Expr *) null_test;
        case_when->result = (Expr *) make_null_const(location);
        case_when->location = location;

        guard->arg = NULL;
        guard->args = list_make1(case_when);
        guard->defresult = (Expr *) result;
        guard->location = location;

        return (Node *) guard;
    }
}

/*
 * Wrap a graph pattern in an EXISTS SubLink.  Used by both
 * EXISTS(pattern) syntax and bare pattern expressions in WHERE.
 */
static Node *make_exists_pattern_sublink(Node *pattern, int location)
{
    cypher_sub_pattern *sub;
    SubLink *n;

    sub = make_ag_node(cypher_sub_pattern);
    sub->kind = CSP_EXISTS;
    sub->pattern = list_make1(pattern);

    n = makeNode(SubLink);
    n->subLinkType = EXISTS_SUBLINK;
    n->subLinkId = 0;
    n->testexpr = NULL;
    n->operName = NIL;
    n->subselect = (Node *) sub;
    n->location = location;

    return (Node *)node_to_agtype((Node *)n, "boolean", location);
}

/*
 * Helper function to build a reduce() grammar node.
 *
 * Follows the openCypher syntax:
 *   reduce(acc = init, var IN list | body)
 *
 * The accumulator `acc` is seeded with `init` and threaded across the
 * elements of `list` (bound to `var`) in list order, with `body` producing
 * the next accumulator value at each step. The result is the final
 * accumulator value, or `init` when the list is empty.
 *
 * The reduce node is wrapped in an EXPR_SUBLINK (scalar subquery) whose
 * subselect is the cypher_reduce node; transform_cypher_reduce() in
 * cypher_clause.c rewrites it into a correlated scalar subquery over an
 * ordered aggregate.
 *
 * The whole thing is then wrapped so the openCypher null/empty-list semantics
 * hold without the transform layer having to special-case them:
 *
 *   CASE WHEN list IS NULL THEN NULL
 *        ELSE COALESCE((reduce subquery), init) END
 *
 * A NULL list yields NULL; an empty list yields `init` (the aggregate runs
 * over zero rows and returns SQL NULL, which COALESCE replaces with init);
 * a non-empty list yields the fold result. The list and init grammar nodes
 * are shared between the reduce node and this guard, which is safe because
 * AGE's expression transformer builds new nodes rather than mutating in place.
 */
static Node *build_reduce_node(char *acc_varname, Node *init_expr,
                               char *elem_varname, Node *list_expr,
                               Node *body_expr, int location)
{
    SubLink *sub;
    cypher_reduce *reduce_node = NULL;
    CoalesceExpr *coalesce;
    NullTest *null_test;
    CaseWhen *case_when;
    CaseExpr *guard;

    reduce_node = make_ag_node(cypher_reduce);
    reduce_node->acc_varname = acc_varname;
    reduce_node->init_expr = init_expr;
    reduce_node->elem_varname = elem_varname;
    reduce_node->list_expr = list_expr;
    reduce_node->body_expr = body_expr;

    sub = makeNode(SubLink);
    sub->subLinkId = 0;
    sub->testexpr = NULL;
    sub->operName = NIL;
    sub->subselect = (Node *) reduce_node;
    sub->location = location;
    sub->subLinkType = EXPR_SUBLINK;

    /* COALESCE((reduce subquery), init) -- empty list falls back to init */
    coalesce = makeNode(CoalesceExpr);
    coalesce->args = list_make2((Node *) sub, init_expr);
    coalesce->location = location;

    /* CASE WHEN list IS NULL THEN NULL ELSE <coalesce> END */
    null_test = makeNode(NullTest);
    null_test->arg = (Expr *) list_expr;
    null_test->nulltesttype = IS_NULL;
    null_test->argisrow = false;
    null_test->location = location;

    case_when = makeNode(CaseWhen);
    case_when->expr = (Expr *) null_test;
    case_when->result = (Expr *) make_null_const(location);
    case_when->location = location;

    guard = makeNode(CaseExpr);
    guard->arg = NULL;
    guard->args = list_make1(case_when);
    guard->defresult = (Expr *) coalesce;
    guard->location = location;

    return (Node *) guard;
}

/* Helper function to create an ExplainStmt node */
static ExplainStmt *make_explain_stmt(List *options)
{
    ExplainStmt *estmt = makeNode(ExplainStmt);
    estmt->query = NULL;
    estmt->options = options;
    return estmt;
}

/* Helper function to validate that return items are properly aliased */
static void validate_return_item_aliases(List *items, ag_scanner_t scanner)
{
    ListCell *li;

    foreach(li, items)
    {
        ResTarget *item = lfirst(li);

        /* variable does not have to be aliased */
        if (IsA(item->val, ColumnRef) || item->name)
            continue;

        ereport(ERROR,
                (errcode(ERRCODE_SYNTAX_ERROR),
                 errmsg("expression item must be aliased"),
                 errhint("Items can be aliased by using AS."),
                 ag_scanner_errposition(item->location, scanner)));
    }
}

/* Helper function to create a default return node (RETURN *) */
static cypher_return *make_default_return_node(int location)
{
    ColumnRef *cr;
    ResTarget *rt;
    cypher_return *n;

    cr = makeNode(ColumnRef);
    cr->fields = list_make1(makeNode(A_Star));
    cr->location = location;

    rt = makeNode(ResTarget);
    rt->name = NULL;
    rt->indirection = NIL;
    rt->val = (Node *)cr;
    rt->location = location;

    n = make_ag_node(cypher_return);
    n->distinct = false;
    n->items = list_make1((Node *)rt);
    n->order_by = NULL;
    n->skip = NULL;
    n->limit = NULL;

    return n;
}
