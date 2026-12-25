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
#line 1 "grammar/cypher_gram.y"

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
/* pgadj: raw patterns and functions stay independent of agtype and AGE catalogs. */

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

#line 110 "generated/cypher_gram.c"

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
  YYSYMBOL_89_ = 89,                       /* '{'  */
  YYSYMBOL_90_ = 90,                       /* '}'  */
  YYSYMBOL_91_ = 91,                       /* ','  */
  YYSYMBOL_92_ = 92,                       /* ';'  */
  YYSYMBOL_93_ = 93,                       /* ':'  */
  YYSYMBOL_94_ = 94,                       /* '|'  */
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
  YYSYMBOL_pgadj_path = 154,               /* pgadj_path  */
  YYSYMBOL_path = 155,                     /* path  */
  YYSYMBOL_anonymous_path = 156,           /* anonymous_path  */
  YYSYMBOL_simple_path_opt_parens = 157,   /* simple_path_opt_parens  */
  YYSYMBOL_simple_path = 158,              /* simple_path  */
  YYSYMBOL_path_node = 159,                /* path_node  */
  YYSYMBOL_path_relationship = 160,        /* path_relationship  */
  YYSYMBOL_rel_types_opt = 161,            /* rel_types_opt  */
  YYSYMBOL_rel_types = 162,                /* rel_types  */
  YYSYMBOL_path_relationship_body = 163,   /* path_relationship_body  */
  YYSYMBOL_label_opt = 164,                /* label_opt  */
  YYSYMBOL_properties_opt = 165,           /* properties_opt  */
  YYSYMBOL_expr = 166,                     /* expr  */
  YYSYMBOL_expr_opt = 167,                 /* expr_opt  */
  YYSYMBOL_expr_list = 168,                /* expr_list  */
  YYSYMBOL_expr_list_opt = 169,            /* expr_list_opt  */
  YYSYMBOL_expr_func = 170,                /* expr_func  */
  YYSYMBOL_expr_func_norm = 171,           /* expr_func_norm  */
  YYSYMBOL_expr_func_subexpr = 172,        /* expr_func_subexpr  */
  YYSYMBOL_expr_subquery = 173,            /* expr_subquery  */
  YYSYMBOL_subquery_pattern = 174,         /* subquery_pattern  */
  YYSYMBOL_property_value = 175,           /* property_value  */
  YYSYMBOL_expr_atom = 176,                /* expr_atom  */
  YYSYMBOL_expr_literal = 177,             /* expr_literal  */
  YYSYMBOL_map = 178,                      /* map  */
  YYSYMBOL_map_keyval_list_opt = 179,      /* map_keyval_list_opt  */
  YYSYMBOL_map_keyval_list = 180,          /* map_keyval_list  */
  YYSYMBOL_map_projection = 181,           /* map_projection  */
  YYSYMBOL_map_projection_elem_list = 182, /* map_projection_elem_list  */
  YYSYMBOL_map_projection_elem = 183,      /* map_projection_elem  */
  YYSYMBOL_list = 184,                     /* list  */
  YYSYMBOL_list_comprehension = 185,       /* list_comprehension  */
  YYSYMBOL_expr_case = 186,                /* expr_case  */
  YYSYMBOL_expr_case_when_list = 187,      /* expr_case_when_list  */
  YYSYMBOL_expr_case_when = 188,           /* expr_case_when  */
  YYSYMBOL_expr_case_default = 189,        /* expr_case_default  */
  YYSYMBOL_expr_var = 190,                 /* expr_var  */
  YYSYMBOL_func_name = 191,                /* func_name  */
  YYSYMBOL_property_key_name = 192,        /* property_key_name  */
  YYSYMBOL_var_name = 193,                 /* var_name  */
  YYSYMBOL_var_name_alias = 194,           /* var_name_alias  */
  YYSYMBOL_var_name_opt = 195,             /* var_name_opt  */
  YYSYMBOL_label_name = 196,               /* label_name  */
  YYSYMBOL_type_name = 197,                /* type_name  */
  YYSYMBOL_symbolic_name = 198,            /* symbolic_name  */
  YYSYMBOL_schema_name = 199,              /* schema_name  */
  YYSYMBOL_reserved_keyword = 200,         /* reserved_keyword  */
  YYSYMBOL_generic_type = 201,             /* generic_type  */
  YYSYMBOL_opt_type_modifiers = 202,       /* opt_type_modifiers  */
  YYSYMBOL_any_operator = 203,             /* any_operator  */
  YYSYMBOL_all_op = 204,                   /* all_op  */
  YYSYMBOL_math_op = 205,                  /* math_op  */
  YYSYMBOL_qual_op = 206,                  /* qual_op  */
  YYSYMBOL_safe_keywords = 207,            /* safe_keywords  */
  YYSYMBOL_conflicted_keywords = 208       /* conflicted_keywords  */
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
#line 255 "grammar/cypher_gram.y"


/* internal alias check */
static bool has_internal_default_prefix(char *str);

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

/* setops */
static Node *make_set_op(SetOperation op, bool all_or_distinct, List *larg,
                         List *rarg);
static Node *make_subquery_returnless_set_op(SetOperation op,
                                             bool all_or_distinct,
                                             List *larg,
                                             List *rarg);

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



#line 445 "generated/cypher_gram.c"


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
#define YYLAST   3631

/* YYNTOKENS -- Number of terminals.  */
#define YYNTOKENS  95
/* YYNNTS -- Number of nonterminals.  */
#define YYNNTS  114
/* YYNRULES -- Number of rules.  */
#define YYNRULES  346
/* YYNSTATES -- Number of states.  */
#define YYNSTATES  604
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
      85,    86,    77,    75,    91,    76,    87,    78,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,    93,    92,
      73,    72,    74,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,    83,     2,    84,    80,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,    89,    94,    90,     2,     2,     2,     2,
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
       0,   342,   342,   366,   375,   385,   395,   404,   416,   420,
     427,   435,   442,   472,   480,   515,   519,   526,   538,   552,
     554,   558,   562,   567,   578,   586,   589,   596,   600,   604,
     612,   615,   622,   623,   624,   629,   632,   636,   640,   647,
     648,   649,   650,   651,   655,   659,   666,   670,   677,   681,
     688,   696,   697,   702,   705,   712,   732,   738,   747,   757,
     763,   770,   771,   774,   781,   794,   811,   815,   822,   834,
     846,   867,   870,   877,   881,   888,   905,   908,   912,   916,
     920,   928,   931,   939,   942,   949,   966,   990,  1004,  1009,
    1016,  1036,  1052,  1066,  1070,  1077,  1089,  1104,  1118,  1122,
    1129,  1147,  1161,  1166,  1175,  1190,  1194,  1201,  1205,  1229,
    1234,  1247,  1250,  1257,  1261,  1268,  1275,  1281,  1292,  1298,
    1302,  1306,  1311,  1322,  1326,  1334,  1335,  1352,  1353,  1368,
    1383,  1384,  1392,  1396,  1404,  1419,  1429,  1447,  1456,  1465,
    1478,  1479,  1482,  1483,  1484,  1488,  1504,  1522,  1540,  1543,
    1551,  1554,  1555,  1573,  1577,  1581,  1585,  1589,  1593,  1597,
    1601,  1605,  1609,  1613,  1617,  1621,  1625,  1629,  1633,  1637,
    1641,  1645,  1649,  1660,  1671,  1675,  1687,  1699,  1711,  1722,
    1740,  1845,  1849,  1853,  1858,  1861,  1865,  1869,  1877,  1880,
    1884,  1885,  1889,  1893,  1898,  1913,  1921,  1930,  1934,  1943,
    1947,  1951,  1957,  1963,  1967,  1971,  1975,  1979,  1986,  2005,
    2041,  2054,  2061,  2062,  2072,  2083,  2094,  2095,  2096,  2097,
    2101,  2105,  2109,  2113,  2117,  2121,  2125,  2126,  2127,  2128,
    2132,  2155,  2158,  2162,  2166,  2173,  2187,  2191,  2198,  2210,
    2222,  2234,  2249,  2266,  2275,  2288,  2292,  2296,  2303,  2315,
    2329,  2333,  2340,  2353,  2358,  2364,  2380,  2390,  2397,  2401,
    2438,  2439,  2450,  2454,  2458,  2462,  2466,  2470,  2471,  2479,
    2480,  2487,  2500,  2505,  2514,  2518,  2522,  2529,  2530,  2534,
    2535,  2536,  2537,  2538,  2539,  2540,  2541,  2542,  2543,  2544,
    2545,  2549,  2553,  2565,  2566,  2567,  2568,  2569,  2570,  2571,
    2572,  2573,  2574,  2575,  2576,  2577,  2578,  2579,  2580,  2581,
    2582,  2583,  2584,  2585,  2586,  2587,  2588,  2589,  2590,  2591,
    2592,  2593,  2594,  2595,  2596,  2597,  2598,  2599,  2600,  2601,
    2602,  2603,  2604,  2605,  2606,  2607,  2608,  2609,  2610,  2611,
    2612,  2613,  2614,  2618,  2619,  2620,  2621
};
#endif

#define YYPACT_NINF (-470)
#define YYTABLE_NINF (-276)

/* YYPACT[STATE-NUM] -- Index in YYTABLE of the portion describing
   STATE-NUM.  */
static const yytype_int16 yypact[] =
{
      27,   113,    61,   -11,  -470,  -470,    26,  -470,  3503,   -11,
    -470,    33,  -470,  -470,  -470,  1724,  -470,   -11,   -11,  -470,
    -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,
    -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,
    -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,
    -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,
    -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,
     -26,  -470,   245,  -470,  -470,  -470,  -470,  -470,  1659,     8,
    -470,     8,  -470,  1436,  1436,  1436,    13,  -470,    -6,   303,
    -470,  -470,    24,  -470,  -470,  -470,  -470,  -470,    77,  -470,
     -11,  -470,  -470,  -470,  3503,  -470,  -470,  -470,  -470,  -470,
    -470,  -470,  -470,    63,    12,    91,  -470,   112,    66,   121,
      16,    94,  -470,  -470,  -470,  -470,   102,  -470,    41,  -470,
     137,  -470,  -470,  -470,  -470,  -470,   127,   129,  1511,   143,
     148,   158,  -470,   151,  1436,  -470,   161,   170,   171,  -470,
    1436,  1436,  1586,  3444,   166,  -470,  -470,  2880,  -470,  -470,
    -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,   169,
    1436,   168,  -470,  1903,  1946,  1136,  1211,  -470,  -470,  -470,
       8,  1436,  -470,   -11,  -470,    -7,  -470,  -470,  1436,  3560,
     986,   260,   176,   260,    96,  -470,   178,     8,   196,   191,
     176,    22,   117,  -470,   137,  -470,  1436,  1436,  1436,  1989,
       4,  -470,  1436,  1061,   193,    42,   193,  1436,  3224,  3303,
     260,  1436,   235,   -10,  2923,   185,   195,    98,  2032,    68,
    -470,  -470,  -470,  -470,   194,   197,   198,  -470,  -470,  -470,
    -470,  -470,  1436,  1436,  1436,  1436,  3444,  1436,  1436,   221,
    1436,   115,   161,  1436,   230,  1436,  1436,  1436,  1436,  1436,
    1286,  1436,  1436,  1436,  1436,  1436,  1436,  1436,  1797,   547,
    1436,  1436,  1436,  3560,  1361,  -470,   -15,  -470,  2111,  1361,
     -15,   -21,  2880,   185,  -470,    33,  -470,    21,    -9,  -470,
    2154,   224,  -470,  1436,   218,  -470,     3,  -470,   107,  -470,
    3444,    25,  -470,   191,   260,   229,  -470,   121,  -470,   252,
     254,  -470,  2966,  3009,  2197,  1436,     4,  1436,  -470,   277,
      69,  1436,   241,  -470,    79,   225,   257,   267,  -470,  -470,
     264,  -470,   250,   258,   263,   251,  3052,  -470,  -470,  -470,
    -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,  -470,
     259,   266,   268,  -470,  -470,   291,  3095,  1436,   270,  1436,
    1436,  -470,  -470,  -470,  3444,  1436,  -470,   387,   387,   387,
     280,  -470,  -470,  3224,   255,  1436,   512,   319,  -470,  3138,
    1436,  3181,   387,   387,   387,   814,  1436,   814,   411,   411,
     411,   642,  2270,   355,   358,   547,  3378,   162,  -470,  -470,
     281,   282,  -470,  2880,  2313,  -470,  -470,  -470,   -15,   352,
    1361,   318,  3560,   -15,   318,  -470,  -470,  -470,  -470,  -470,
    1436,  -470,  3560,  1436,   100,  -470,  -470,  -470,   286,  -470,
    -470,    30,   295,  -470,   308,   293,   313,  1436,  1436,  1436,
    1436,  1436,   353,  2880,  -470,  -470,   103,  -470,  -470,  -470,
      33,   468,  -470,  -470,  -470,  3444,  -470,  1436,  3303,  -470,
    1436,  1436,  2880,  1436,   324,  2880,   296,  2880,  1436,  -470,
     255,  -470,   255,   358,  -470,  1436,  -470,  -470,  -470,  1797,
    1436,   318,  1436,  -470,  1436,   347,  -470,   318,   347,  -470,
    -470,  -470,    -9,  -470,  3444,   307,  -470,  -470,  3444,   317,
    -470,   168,   168,   226,   441,  2880,  -470,  -470,   193,  -470,
     733,  -470,  1722,   816,  2356,  1436,  -470,  1436,  1436,   110,
    2880,   311,  -470,  2880,   347,   312,  -470,  1860,  2880,  1436,
    -470,   347,   264,  -470,    30,  -470,   316,  -470,    88,    28,
    1436,  1436,  -470,  -470,  1436,   260,  1436,  -470,   568,  2399,
    2880,  -470,  -470,  -470,  1436,  -470,  -470,  -470,  -470,  -470,
    2880,   264,  -470,   326,   909,  -470,  -470,   391,   402,  -470,
      30,   335,  2442,  2521,   278,  2600,   380,  2679,  -470,  1436,
    -470,  -470,  -470,  -470,  3444,  -470,   421,   343,  -470,  -470,
    -470,  -470,  1436,  -470,  2758,  -470,  -470,  -470,  -470,   730,
    -470,  1436,  2801,  -470
};

/* YYDEFACT[STATE-NUM] -- Default reduction number in state STATE-NUM.
   Performed when YYTABLE does not specify something else to do.  Zero
   means the default is an error.  */
static const yytype_int16 yydefact[] =
{
      25,    25,     0,    19,     8,    30,    25,    25,     0,    19,
       1,    23,    20,     2,    24,    35,    25,    19,    19,   116,
     293,   294,   295,   296,   297,   298,   299,   300,   301,   302,
     303,   304,   305,   306,   307,   308,   309,   310,   311,   312,
     313,   314,   315,   316,   317,   318,   319,   320,   321,   322,
     323,   324,   325,   326,   327,   328,   329,   330,   331,   332,
     333,   334,   335,   336,   338,   337,   339,   340,   341,   342,
       0,   113,   122,   117,     3,    21,    22,    25,     0,     0,
     102,     0,    88,     0,     0,     0,    34,    31,     0,    27,
      37,    32,     0,    33,    39,    40,    41,    42,     0,    43,
      19,     5,     4,    25,     0,   119,   118,   121,   120,   115,
       9,   266,    53,    11,     0,     0,   255,   259,     0,   266,
     262,    91,   127,   123,   125,   129,   130,   132,     0,   259,
     105,   220,   221,   222,   213,   291,   293,   296,   302,   303,
     305,   314,   224,   321,   322,   225,   324,   328,   332,   223,
       0,   188,   262,   231,    97,    98,   215,   100,   218,   190,
     191,   219,   183,   212,   226,   227,   228,   229,   216,   217,
       0,    92,    93,     0,     0,     0,     0,    28,    26,    38,
       0,     0,     6,    19,   114,     0,    46,    30,     0,     0,
       0,     0,     0,   262,     0,   263,   148,     0,     0,   147,
       0,     0,     0,   104,   106,   107,     0,     0,   337,     0,
     254,   250,     0,     0,    53,     0,    53,     0,   156,     0,
       0,     0,   174,   215,   186,   189,     0,   130,     0,   255,
     343,   344,   345,   346,     0,   232,     0,   267,   258,   268,
     269,   270,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,   184,     0,     0,     0,   164,
       0,     0,     0,     0,   311,    70,    71,    66,    69,   311,
      71,   111,   186,   101,     7,    23,    10,    89,   111,    15,
      18,    12,   256,   311,     0,   192,     0,   257,     0,   131,
       0,   150,   124,   147,   262,     0,   133,     0,   128,     0,
       0,   108,     0,     0,     0,     0,   254,     0,   251,     0,
       0,   311,     0,   199,     0,     0,    44,    45,    48,    30,
     111,    52,     0,     0,     0,     0,     0,   277,   290,   288,
     289,   287,   285,   286,   279,   280,   281,   282,   283,   284,
     267,     0,     0,   274,   278,     0,     0,     0,     0,     0,
       0,   242,   214,   230,     0,     0,    99,   158,   160,   162,
     273,   265,   182,   154,   177,     0,   171,     0,   172,   153,
       0,   155,   157,   159,   161,   165,     0,   166,   167,   168,
     169,   170,   185,     0,   180,   163,     0,     0,   236,   239,
       0,   259,    94,    96,    95,   260,    90,   261,    71,     0,
       0,    81,     0,    71,    81,    87,    53,    34,    50,    54,
       0,    13,     0,     0,     0,   194,   193,   126,   149,   264,
     152,   150,     0,   151,     0,   140,   137,     0,     0,     0,
       0,     0,     0,   253,   249,   196,     0,   202,   200,   209,
      23,    51,   210,   197,   198,     0,   208,     0,     0,   292,
       0,     0,   112,     0,   171,   187,     0,   233,     0,   271,
     176,   173,   175,   181,   178,   184,   241,   238,   235,     0,
       0,    81,     0,    67,     0,    83,    68,    81,    83,    47,
      16,    17,   111,   195,     0,     0,   134,   139,     0,    56,
     138,   110,   109,   171,   171,   252,   248,   201,    53,   211,
     171,   276,     0,   171,     0,     0,   244,     0,     0,     0,
     185,     0,   237,   240,    83,    72,    73,    76,    82,     0,
      65,    83,   111,    14,   150,   136,   141,   142,    59,   150,
       0,     0,    49,    30,     0,     0,     0,   243,     0,     0,
     234,   272,   179,    64,     0,    77,    78,    79,    80,    75,
      84,   111,    86,     0,     0,    63,    55,    57,     0,    60,
     150,     0,     0,     0,    51,     0,     0,     0,   245,     0,
     246,    74,    85,   135,     0,   143,    62,     0,   145,   203,
     204,   205,     0,   206,     0,   144,    61,    58,   146,     0,
     247,     0,     0,   207
};

/* YYPGOTO[NTERM-NUM].  */
static const yytype_int16 yypgoto[] =
{
    -470,  -470,    48,   413,    10,    14,     9,  -277,  -470,  -470,
    -470,  -186,  -470,  -470,  -470,   348,   216,  -109,   -72,  -470,
    -470,  -207,  -470,  -470,  -145,  -143,  -470,   357,  -153,    36,
    -264,  -470,  -103,  -470,  -329,  -452,   364,  -470,  -470,  -470,
    -470,  -470,  -238,   187,  -470,  -470,   213,  -470,  -470,  -470,
    -470,  -470,   256,  -250,  -470,   354,  -470,  -470,   279,   275,
     -51,   -77,  -470,   -86,   261,  -470,  -470,  -470,   165,  -470,
    -411,   -40,     7,  -171,  -470,  -470,   -57,  -470,  -470,  -470,
    -470,  -470,  -470,  -290,  -470,  -470,  -470,  -470,     6,  -470,
    -470,  -470,   283,  -198,   172,   -73,  -470,  -129,   -64,  -360,
     183,  -469,  -470,   109,  -213,  -470,  -470,  -470,    37,  -470,
    -470,   323,    -8,  -470
};

/* YYDEFGOTO[NTERM-NUM].  */
static const yytype_int16 yydefgoto[] =
{
       0,     2,     3,   417,   288,   289,    13,    77,     4,     5,
      14,    15,    87,    88,    89,    90,   325,   326,   327,   186,
     328,   187,   539,   566,   567,   568,   569,   418,   276,   277,
     411,   525,   526,   559,   485,   530,   419,    91,    92,    93,
      94,    95,   171,   172,    96,   154,   155,    97,    98,    99,
     203,   204,   205,   358,    70,    71,    72,   109,   121,   122,
     123,   156,   125,   126,   127,   200,   499,   536,   305,   301,
     432,   282,   393,   225,   226,   158,   159,   160,   161,   331,
     333,   162,   163,   164,   234,   235,   165,   397,   398,   166,
     167,   168,   210,   211,   319,   169,   115,   400,   116,   406,
     196,   428,   370,   117,   238,   239,   372,   469,   352,   353,
     354,   170,   118,   241
};

/* YYTABLE[YYPACT[STATE-NUM]] -- What to do in state STATE-NUM.  If
   positive, shift that token.  If negative, reduce the rule whose
   number is the opposite.  If YYTABLE_NINF, syntax error.  */
static const yytype_int16 yytable[] =
{
      73,   287,   124,   185,   124,   114,   351,   329,   416,   329,
     283,   433,   318,   -29,   119,   128,   414,   128,    74,   296,
     495,   113,   111,   280,   236,   534,   101,   102,   307,   537,
     130,   415,   430,   371,   194,   430,   532,   430,   421,   409,
     317,   320,   324,   157,   173,   174,    78,   357,   111,     9,
      75,   175,   486,    11,    17,    18,   195,   285,   357,   357,
     103,    10,   491,   176,   100,   104,   227,     1,    76,   180,
     197,   315,   553,    82,   223,  -263,   410,   -29,   175,   561,
     452,    12,   420,   286,  -111,   488,    85,   429,   229,   426,
     176,   565,    16,   120,   360,   585,    73,   431,   209,   189,
     570,   193,   -62,   124,   218,   -29,   298,   120,   181,   182,
     222,   224,   228,   201,   153,   595,   128,   153,   318,   153,
     124,   408,   424,   563,   124,   110,   413,   120,   571,   195,
     269,     6,   291,   128,   188,   278,   278,   330,   332,   330,
    -255,   433,   334,   451,   481,   240,   302,   309,   290,   487,
     446,   183,   524,   191,  -255,   445,   355,  -255,   531,   587,
     360,  -263,   310,   377,   378,   448,   312,   313,   314,   198,
     360,   198,   199,   508,   199,   198,   190,   336,   199,     7,
     198,   356,   299,   199,   299,   197,   493,   202,   129,   507,
     129,   360,   284,   427,   360,   399,   551,  -256,     8,   501,
     502,   360,   157,   367,   368,   369,   192,   373,   374,   405,
     376,   240,   206,   379,   207,   381,   382,   383,   384,   385,
     387,   388,   389,   390,   391,   392,   394,   395,   212,   129,
     173,   403,   404,   213,   278,   466,   217,   214,   240,   278,
     195,   246,   533,   215,   433,   351,   219,   216,   105,   433,
     246,   106,   478,   479,   248,   220,   221,   242,   268,   270,
     240,   193,   237,   248,   249,   407,   111,   477,  -276,  -276,
     246,   300,   303,   249,   304,   314,   360,   443,   120,   361,
     433,   429,   562,  -276,   363,   429,   107,   254,   364,   129,
     375,   365,   240,  -276,   540,   423,   254,   519,   292,   380,
     297,   543,   129,    78,   425,   436,   129,   489,   108,   265,
     437,   582,   438,   266,   444,   449,  -276,   462,   265,   464,
     465,   285,   266,   -89,   129,   467,   509,   447,   350,   129,
      82,   450,   357,    79,  -103,   470,   453,    80,   265,   246,
     472,   456,   266,    85,   454,  -275,   473,   176,   405,    81,
     455,   429,   248,   458,   459,   237,   240,   574,   405,    83,
     -36,    84,   249,   460,   463,   468,  -276,  -276,   471,   475,
     278,   429,   -36,   246,   480,  -267,   482,   401,   484,   494,
     290,   496,   129,   290,   497,   254,   498,   500,   240,   518,
     506,   529,   515,   535,   538,   552,   135,   173,   173,   503,
     504,   505,   246,   554,   407,   -61,   399,   265,   516,   237,
     564,   266,   583,   129,   407,   248,   586,   510,   517,   588,
     512,   513,   592,   514,   565,   249,   246,   598,    86,   250,
     251,   330,   335,   492,   490,   520,   542,   179,   252,   248,
     523,   596,   527,   597,   528,   177,   483,   240,   254,   249,
     240,   581,   178,   250,   251,   366,   246,   402,   184,   281,
     311,   306,   259,   260,   261,   262,   263,   264,   434,   248,
     265,   240,   254,   237,   266,   548,   308,   549,   550,   249,
     267,   576,   521,  -276,  -276,   522,   240,   435,   442,   560,
     240,   264,   316,    78,   265,   511,   267,   267,   266,     0,
     572,   573,   254,     0,   575,   237,   577,     0,     0,   541,
       0,     0,     0,   -89,   527,     0,     0,     0,     0,     0,
      82,   129,     0,     0,   265,   175,     0,   246,   266,     0,
       0,   129,   267,    85,     0,     0,     0,   176,     0,   594,
     248,   267,     0,     0,     0,   267,     0,   267,     0,     0,
     249,   267,   599,     0,  -276,  -276,   240,     0,     0,     0,
       0,   602,   246,     0,   237,     0,     0,   350,     0,     0,
       0,     0,     0,   254,     0,   248,   240,   135,     0,   243,
     244,   245,     0,   246,     0,   249,     0,   247,   401,   250,
     251,     0,   267,     0,     0,   265,   248,     0,     0,   266,
       0,   267,     0,   237,     0,   267,   249,   237,   254,     0,
     250,   251,     0,   267,     0,     0,     0,     0,     0,   252,
       0,   253,     0,     0,   261,   262,   263,   264,     0,   254,
     265,     0,     0,     0,   266,   267,   267,   267,   255,     0,
     256,   257,   258,   259,   260,   261,   262,   263,   264,     0,
       0,   265,   578,     0,   129,   266,     0,   246,     0,   267,
       0,     0,   579,     0,     0,     0,     0,     0,     0,     0,
     248,     0,     0,   237,     0,     0,     0,     0,     0,   267,
     249,     0,     0,     0,   250,   251,     0,     0,     0,     0,
     267,   267,   267,   237,     0,     0,   267,   267,     0,   267,
       0,     0,   267,   254,   267,   267,   267,   267,   267,     0,
     267,   267,   267,   267,   267,   267,     0,   267,   267,     0,
       0,     0,     0,     0,     0,   265,   267,   267,     0,   266,
       0,     0,     0,     0,     0,     0,     0,     0,     0,   135,
       0,   243,   244,   245,     0,   246,     0,     0,   246,   247,
       0,     0,     0,     0,     0,     0,     0,     0,   248,     0,
       0,   248,     0,     0,     0,     0,   267,     0,   249,     0,
       0,   249,   250,   251,     0,  -276,  -276,     0,     0,     0,
       0,   252,     0,   253,     0,   267,     0,   267,   267,     0,
     267,   254,     0,   267,   254,   267,   267,     0,     0,     0,
     255,   544,   256,   257,   258,   259,   260,   261,   262,   263,
     264,     0,     0,   265,     0,     0,   265,   266,     0,     0,
     266,     0,     0,   135,   601,     0,   267,   267,   267,   246,
       0,   246,     0,   267,     0,   267,   267,   267,     0,     0,
       0,     0,   248,   267,   248,     0,   267,     0,     0,     0,
     267,   267,   249,     0,   249,     0,   250,   251,  -276,  -276,
       0,     0,     0,     0,     0,   252,     0,     0,     0,     0,
       0,   267,   267,   267,     0,   254,     0,   254,     0,     0,
       0,     0,     0,   267,   546,     0,     0,     0,     0,     0,
       0,   261,   262,   263,   264,   267,   267,   265,   267,   265,
     267,   266,     0,   266,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,   111,     0,   267,     0,     0,
       0,     0,   267,     0,     0,   267,    20,    21,    22,    23,
      24,    25,    26,    27,    28,    29,    30,    31,    32,    33,
      34,    35,    36,    37,    38,    39,   230,    40,    41,    42,
     231,    43,    44,    45,    46,    47,    48,    49,   232,    50,
      51,    52,    53,    54,    55,    56,    57,    58,    59,    60,
      61,    62,   233,    63,     0,    64,    65,    66,    67,    68,
      69,     0,     0,     0,     0,     0,     0,     0,     0,   131,
     132,   133,   111,   134,     0,   135,     0,     0,     0,     0,
       0,     0,   584,   136,    21,    22,   137,    24,    25,    26,
      27,    28,   138,   139,    31,   140,    33,    34,    35,    36,
      37,   293,    39,     0,    40,   141,    42,   142,    43,    44,
      45,    46,    47,   143,   144,   145,    50,   146,    52,    53,
      54,   147,    56,    57,    58,   148,    60,    61,    62,   149,
      63,     0,    64,    65,    66,    67,    68,    69,     0,     0,
       0,     0,   150,   294,   131,   132,   133,   111,   134,   151,
     135,   152,   295,     0,     0,   153,     0,     0,   136,    21,
      22,   137,    24,    25,    26,    27,    28,   138,   139,    31,
     140,    33,    34,    35,    36,    37,   321,    39,     0,    40,
     141,    42,   142,    43,    44,    45,    46,    47,   143,   144,
     145,    50,   146,    52,    53,    54,   147,    56,    57,    58,
     148,    60,    61,    62,   149,    63,     0,    64,    65,    66,
      67,    68,    69,     0,     0,     0,     0,   150,   322,   131,
     132,   133,   111,   134,   151,   135,   152,   323,     0,     0,
     153,     0,     0,   136,    21,    22,   137,    24,    25,    26,
      27,    28,   138,   139,    31,   140,    33,    34,    35,    36,
      37,   274,    39,     0,    40,   141,    42,   142,    43,    44,
      45,    46,    47,   143,   144,   145,    50,   146,    52,    53,
      54,   147,    56,    57,    58,   148,    60,    61,    62,   149,
      63,     0,    64,    65,    66,    67,    68,    69,     0,     0,
       0,     0,   150,   275,   131,   132,   133,   111,   134,   151,
     135,   152,     0,     0,     0,   153,     0,     0,   136,    21,
      22,   137,    24,    25,    26,    27,    28,   138,   139,    31,
     140,    33,    34,    35,    36,    37,   279,    39,     0,    40,
     141,    42,   142,    43,    44,    45,    46,    47,   143,   144,
     145,    50,   146,    52,    53,    54,   147,    56,    57,    58,
     148,    60,    61,    62,   149,    63,     0,    64,    65,    66,
      67,    68,    69,     0,     0,     0,     0,   150,   275,   131,
     132,   133,   111,   134,   151,   135,   152,     0,     0,     0,
     153,     0,     0,   136,    21,    22,   137,    24,    25,    26,
      27,    28,   138,   139,    31,   140,    33,    34,    35,    36,
      37,    38,    39,     0,    40,   141,    42,   142,    43,    44,
      45,    46,    47,   143,   144,   145,    50,   146,    52,    53,
      54,   147,    56,    57,    58,   148,    60,    61,    62,   149,
      63,     0,    64,    65,    66,    67,    68,    69,     0,     0,
     386,     0,   150,     0,   131,   132,   133,   111,   134,   151,
     135,   152,     0,     0,     0,   153,     0,     0,   136,    21,
      22,   137,    24,    25,    26,    27,    28,   138,   139,    31,
     140,    33,    34,    35,    36,    37,    38,    39,     0,    40,
     141,    42,   142,    43,    44,    45,    46,    47,   143,   144,
     145,    50,   146,    52,    53,    54,   147,    56,    57,    58,
     148,    60,    61,    62,   149,    63,     0,    64,    65,    66,
      67,    68,    69,     0,     0,     0,     0,   150,   275,   131,
     132,   133,   111,   134,   151,   135,   152,     0,     0,     0,
     153,     0,     0,   136,    21,    22,   137,    24,    25,    26,
      27,    28,   138,   139,    31,   140,    33,    34,    35,    36,
      37,    38,    39,     0,    40,   141,    42,   142,    43,    44,
      45,    46,    47,   143,   144,   145,    50,   146,    52,    53,
      54,   147,    56,    57,    58,   148,    60,    61,    62,   149,
      63,     0,    64,    65,    66,    67,    68,    69,     0,     0,
       0,     0,   150,     0,   131,   132,   133,   111,   134,   151,
     135,   152,     0,     0,     0,   153,     0,     0,   136,    21,
      22,   137,    24,    25,    26,    27,    28,   138,   139,    31,
     140,    33,    34,    35,    36,    37,    38,    39,     0,    40,
     141,    42,   142,    43,    44,    45,    46,    47,   143,   144,
     145,    50,   146,    52,    53,    54,   147,    56,    57,    58,
     148,    60,    61,    62,   149,    63,     0,    64,   208,    66,
      67,    68,    69,     0,     0,     0,     0,   150,     0,   131,
     132,   133,   111,   134,   151,   135,   152,     0,     0,     0,
     153,     0,     0,   136,    21,    22,   137,    24,    25,    26,
      27,    28,   138,   139,    31,   140,    33,    34,    35,    36,
      37,    38,    39,     0,    40,   141,    42,   142,    43,    44,
      45,    46,    47,   143,   144,   145,    50,   146,    52,    53,
      54,   147,    56,    57,    58,   148,    60,    61,    62,   149,
      63,     0,    64,    65,    66,    67,    68,    69,     0,     0,
       0,     0,   150,     0,     0,   111,     0,     0,     0,   151,
       0,   152,     0,     0,     0,   153,    20,    21,    22,    23,
      24,    25,    26,    27,    28,    29,    30,    31,    32,    33,
      34,    35,    36,    37,    38,    39,     0,    40,    41,    42,
       0,    43,    44,    45,    46,    47,    48,    49,     0,    50,
      51,    52,    53,    54,    55,    56,    57,    58,    59,    60,
      61,    62,     0,    63,     0,    64,    65,    66,    67,    68,
      69,   135,     0,   243,   244,   245,     0,   246,     0,     0,
       0,   247,     0,     0,     0,     0,     0,     0,   112,    78,
     248,     0,     0,     0,    79,  -103,     0,     0,    80,     0,
     249,     0,     0,     0,   250,   251,     0,     0,     0,   -89,
      81,     0,     0,   252,     0,   253,    82,     0,     0,     0,
      83,     0,    84,   254,     0,     0,     0,     0,     0,    85,
       0,     0,   255,     0,   256,   257,   258,   259,   260,   261,
     262,   263,   264,   111,     0,   265,     0,     0,     0,   266,
       0,     0,     0,   545,    20,    21,    22,    23,    24,    25,
      26,    27,    28,    29,    30,    31,    32,    33,    34,    35,
      36,    37,    38,    39,   230,    40,    41,    42,   231,    43,
      44,    45,    46,    47,    48,    49,   232,    50,    51,    52,
      53,    54,    55,    56,    57,    58,    59,    60,    61,    62,
     233,    63,     0,    64,    65,    66,    67,    68,    69,   135,
       0,   243,   244,   245,     0,   246,     0,     0,     0,   247,
       0,     0,   555,   556,   396,     0,     0,     0,   248,     0,
       0,     0,   557,   558,     0,     0,     0,     0,   249,     0,
       0,     0,   250,   251,     0,     0,     0,     0,     0,     0,
       0,   252,   135,   253,   243,   244,   245,     0,   246,   271,
       0,   254,   247,     0,     0,     0,     0,     0,     0,     0,
     255,   248,   256,   257,   258,   259,   260,   261,   262,   263,
     264,   249,     0,   265,     0,   250,   251,   266,     0,     0,
       0,     0,     0,     0,   252,   135,   253,   243,   244,   245,
       0,   246,     0,     0,   254,   247,     0,   273,     0,     0,
       0,     0,     0,   255,   248,   272,   257,   258,   259,   260,
     261,   262,   263,   264,   249,     0,   265,     0,   250,   251,
     266,     0,     0,     0,     0,     0,     0,   252,   135,   253,
     243,   244,   245,     0,   246,     0,     0,   254,   247,     0,
       0,     0,     0,     0,     0,     0,   255,   248,   256,   257,
     258,   259,   260,   261,   262,   263,   264,   249,     0,   265,
       0,   250,   251,   266,     0,     0,     0,     0,     0,     0,
     252,   135,   253,   243,   244,   245,     0,   246,     0,     0,
     254,   247,     0,     0,     0,     0,   315,     0,     0,   255,
     248,   256,   257,   258,   259,   260,   261,   262,   263,   264,
     249,     0,   265,     0,   250,   251,   266,     0,     0,     0,
       0,     0,     0,   252,     0,   253,     0,     0,     0,     0,
       0,     0,     0,   254,     0,     0,     0,     0,     0,     0,
       0,     0,   255,     0,   256,   257,   258,   259,   260,   261,
     262,   263,   264,     0,     0,   265,     0,     0,   362,   266,
     135,     0,   243,   244,   245,     0,   246,     0,     0,     0,
     247,     0,   412,     0,     0,     0,     0,     0,     0,   248,
       0,     0,     0,     0,     0,     0,     0,     0,     0,   249,
       0,     0,     0,   250,   251,     0,     0,     0,     0,     0,
       0,     0,   252,   135,   253,   243,   244,   245,     0,   246,
       0,     0,   254,   247,     0,   422,     0,     0,     0,     0,
       0,   255,   248,   256,   257,   258,   259,   260,   261,   262,
     263,   264,   249,     0,   265,     0,   250,   251,   266,     0,
       0,     0,     0,     0,     0,   252,   135,   253,   243,   244,
     245,     0,   246,     0,     0,   254,   247,     0,     0,     0,
       0,     0,     0,     0,   255,   248,   256,   257,   258,   259,
     260,   261,   262,   263,   264,   249,     0,   265,     0,   250,
     251,   266,     0,     0,     0,     0,     0,     0,   252,     0,
     253,     0,     0,     0,     0,     0,     0,     0,   254,   441,
       0,     0,     0,     0,     0,     0,     0,   255,     0,   256,
     257,   258,   259,   260,   261,   262,   263,   264,     0,   135,
     265,   243,   244,   245,   266,   246,     0,     0,     0,   247,
       0,     0,     0,     0,     0,     0,     0,     0,   248,     0,
       0,     0,     0,     0,     0,     0,     0,     0,   249,     0,
       0,     0,   250,   251,     0,     0,     0,     0,     0,     0,
       0,   252,   135,   253,  -157,  -157,  -157,     0,   246,  -157,
       0,   254,  -157,     0,     0,     0,     0,     0,     0,     0,
     255,   248,   256,   257,   258,   259,   260,   261,   262,   263,
     264,   249,     0,   265,   474,   250,   251,   266,     0,     0,
       0,     0,     0,     0,   252,   135,  -157,   243,   244,   245,
       0,   246,     0,     0,   254,   247,     0,     0,     0,     0,
       0,     0,     0,  -157,   248,  -157,  -157,  -157,   259,   260,
     261,   262,   263,   264,   249,     0,   265,     0,   250,   251,
     266,     0,     0,     0,     0,     0,     0,   252,   135,   253,
     243,   244,   245,     0,   246,     0,     0,   254,   247,     0,
       0,     0,     0,     0,     0,     0,   255,   248,   256,   257,
     258,   259,   260,   261,   262,   263,   264,   249,     0,   265,
     547,   250,   251,   266,     0,     0,     0,     0,     0,     0,
     252,   135,   253,   243,   244,   245,     0,   246,     0,     0,
     254,   247,     0,     0,     0,     0,     0,     0,     0,   255,
     248,   256,   257,   258,   259,   260,   261,   262,   263,   264,
     249,     0,   265,   580,   250,   251,   266,     0,     0,     0,
       0,     0,     0,   252,     0,   253,     0,     0,     0,     0,
       0,     0,     0,   254,     0,     0,     0,     0,     0,     0,
       0,     0,   255,     0,   256,   257,   258,   259,   260,   261,
     262,   263,   264,     0,     0,   265,     0,     0,   589,   266,
     135,     0,   243,   244,   245,     0,   246,     0,     0,     0,
     247,     0,     0,     0,     0,     0,     0,     0,     0,   248,
       0,     0,     0,     0,     0,     0,     0,     0,     0,   249,
       0,     0,     0,   250,   251,     0,     0,     0,     0,     0,
       0,     0,   252,     0,   253,     0,     0,     0,     0,     0,
       0,     0,   254,     0,     0,     0,     0,     0,     0,     0,
       0,   255,     0,   256,   257,   258,   259,   260,   261,   262,
     263,   264,     0,     0,   265,     0,     0,   590,   266,   135,
       0,   243,   244,   245,     0,   246,     0,     0,     0,   247,
       0,     0,     0,     0,     0,     0,     0,     0,   248,     0,
       0,     0,     0,     0,     0,     0,     0,     0,   249,     0,
       0,     0,   250,   251,     0,     0,     0,     0,     0,     0,
       0,   252,     0,   253,     0,     0,     0,     0,     0,     0,
       0,   254,     0,     0,     0,     0,     0,     0,     0,     0,
     255,     0,   256,   257,   258,   259,   260,   261,   262,   263,
     264,     0,     0,   265,     0,     0,   591,   266,   135,     0,
     243,   244,   245,     0,   246,     0,     0,     0,   247,     0,
       0,     0,     0,     0,     0,     0,     0,   248,     0,     0,
       0,     0,     0,     0,     0,     0,     0,   249,     0,     0,
       0,   250,   251,     0,     0,     0,     0,     0,     0,     0,
     252,     0,   253,     0,     0,     0,     0,     0,     0,     0,
     254,     0,     0,     0,     0,     0,     0,     0,     0,   255,
       0,   256,   257,   258,   259,   260,   261,   262,   263,   264,
       0,     0,   265,     0,     0,   593,   266,   135,     0,   243,
     244,   245,     0,   246,     0,     0,     0,   247,     0,     0,
       0,     0,     0,     0,     0,     0,   248,     0,     0,     0,
       0,     0,     0,     0,     0,     0,   249,     0,     0,     0,
     250,   251,     0,     0,     0,     0,     0,     0,     0,   252,
     135,   253,   243,   244,   245,     0,   246,     0,     0,   254,
     247,     0,     0,     0,     0,     0,     0,     0,   255,   248,
     256,   257,   258,   259,   260,   261,   262,   263,   264,   249,
       0,   265,   600,   250,   251,   266,     0,     0,     0,     0,
       0,     0,   252,     0,   253,     0,     0,     0,     0,     0,
       0,     0,   254,     0,     0,     0,     0,     0,     0,     0,
       0,   255,     0,   256,   257,   258,   259,   260,   261,   262,
     263,   264,     0,     0,   265,     0,     0,   603,   266,   135,
       0,   243,   244,   245,     0,   246,     0,     0,     0,   247,
       0,     0,     0,     0,     0,     0,     0,     0,   248,     0,
       0,     0,     0,     0,     0,     0,     0,     0,   249,     0,
       0,     0,   250,   251,     0,     0,     0,     0,     0,     0,
       0,   252,   135,   253,   243,   244,   245,     0,   246,     0,
       0,   254,   247,     0,     0,     0,     0,     0,     0,     0,
     255,   248,   256,   257,   258,   259,   260,   261,   262,   263,
     264,   249,     0,   265,     0,   359,   251,   266,     0,     0,
       0,     0,     0,     0,   252,   135,   253,   243,   244,   245,
       0,   246,     0,     0,   254,   247,     0,     0,     0,     0,
       0,     0,     0,   255,   248,   256,   257,   258,   259,   260,
     261,   262,   263,   264,   249,     0,   265,     0,   439,   251,
     266,     0,     0,     0,     0,     0,     0,   252,   135,   253,
     243,   244,   245,     0,   246,     0,     0,   254,   247,     0,
       0,     0,     0,     0,     0,     0,   255,   248,   256,   257,
     258,   259,   260,   261,   262,   263,   264,   249,     0,   265,
       0,   440,   251,   266,     0,     0,     0,     0,     0,     0,
     252,   135,   253,   243,   244,   245,     0,   246,     0,     0,
     254,   247,     0,     0,     0,     0,     0,     0,     0,   255,
     248,   256,   257,   258,   259,   260,   261,   262,   263,   264,
     249,     0,   265,     0,   457,   251,   266,     0,     0,     0,
       0,     0,     0,   252,   135,   253,   243,   244,   245,     0,
     246,     0,     0,   254,   247,     0,     0,     0,     0,     0,
       0,     0,   255,   248,   256,   257,   258,   259,   260,   261,
     262,   263,   264,   249,     0,   265,     0,   461,   251,   266,
       0,     0,     0,     0,     0,     0,   252,   135,   253,   243,
     244,   245,     0,   246,     0,     0,   254,   247,     0,     0,
       0,     0,     0,     0,     0,   255,   248,   256,   257,   258,
     259,   260,   261,   262,   263,   264,   249,     0,   265,     0,
     250,   251,   266,     0,     0,     0,     0,     0,     0,   252,
     135,     0,   243,   244,   245,     0,   246,     0,     0,   254,
     247,     0,     0,     0,     0,     0,     0,     0,   255,   248,
     256,   257,   258,   259,   260,   261,   262,   263,   264,   249,
       0,   265,     0,   250,   251,   266,     0,     0,     0,     0,
       0,     0,   252,   135,     0,   243,   244,   245,     0,   246,
       0,     0,   254,     0,     0,     0,     0,     0,     0,     0,
       0,     0,   248,   256,   257,   258,   259,   260,   261,   262,
     263,   264,   249,     0,   265,     0,   250,   251,   266,     0,
       0,     0,     0,     0,     0,   252,     0,     0,     0,     0,
       0,     0,     0,     0,     0,   254,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,   256,   257,   258,   259,
     260,   261,   262,   263,   264,     0,     0,   265,     0,   111,
       0,   266,   337,     0,   338,   339,   340,     0,     0,     0,
      20,    21,    22,    23,    24,    25,    26,    27,    28,    29,
      30,    31,    32,    33,    34,    35,    36,    37,    38,    39,
     230,    40,    41,    42,   231,    43,    44,    45,    46,    47,
      48,    49,   232,    50,    51,    52,    53,    54,    55,    56,
      57,    58,    59,    60,    61,    62,   233,    63,     0,    64,
      65,    66,    67,    68,    69,   341,   342,   343,   344,   345,
     346,   347,   348,   349,   111,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,    20,    21,    22,    23,    24,
      25,    26,    27,    28,    29,    30,    31,    32,    33,    34,
      35,    36,    37,    38,    39,   230,    40,    41,    42,   231,
      43,    44,    45,    46,    47,    48,    49,   232,    50,    51,
      52,    53,    54,    55,    56,    57,    58,    59,    60,    61,
      62,   233,    63,     0,    64,    65,    66,    67,    68,    69,
     111,     0,     0,     0,     0,   476,     0,     0,     0,     0,
       0,    20,    21,    22,    23,    24,    25,    26,    27,    28,
      29,    30,    31,    32,    33,    34,    35,    36,    37,    38,
      39,   230,    40,    41,    42,   231,    43,    44,    45,    46,
      47,    48,    49,   232,    50,    51,    52,    53,    54,    55,
      56,    57,    58,    59,    60,    61,    62,   233,    63,    19,
      64,    65,    66,    67,    68,    69,     0,     0,     0,     0,
      20,    21,    22,    23,    24,    25,    26,    27,    28,    29,
      30,    31,    32,    33,    34,    35,    36,    37,    38,    39,
       0,    40,    41,    42,     0,    43,    44,    45,    46,    47,
      48,    49,     0,    50,    51,    52,    53,    54,    55,    56,
      57,    58,    59,    60,    61,    62,   111,    63,     0,    64,
      65,    66,    67,    68,    69,     0,     0,    20,    21,    22,
      23,    24,    25,    26,    27,    28,    29,    30,    31,    32,
      33,    34,    35,    36,    37,    38,    39,     0,    40,    41,
      42,     0,    43,    44,    45,    46,    47,    48,    49,     0,
      50,    51,    52,    53,    54,    55,    56,    57,    58,    59,
      60,    61,    62,     0,    63,     0,    64,    65,    66,    67,
      68,    69
};

static const yytype_int16 yycheck[] =
{
       8,   187,    79,   112,    81,    78,   219,   214,   285,   216,
     181,   301,   210,     0,     6,    79,   280,    81,     9,   190,
     431,    78,     6,   176,   153,   494,    17,    18,     6,   498,
      81,   281,     7,   246,   120,     7,   488,     7,   288,    54,
      36,   212,   213,    83,    84,    85,    25,    68,     6,     1,
      17,    57,   412,    64,     6,     7,   120,    64,    68,    68,
      86,     0,   422,    69,    16,    91,   152,    40,    35,    45,
      91,    67,   524,    52,   151,     7,    91,    64,    57,   531,
     330,    92,    91,    90,    94,   414,    65,   300,   152,    86,
      69,     3,    66,    85,    91,   564,   104,    72,   138,    87,
      72,    85,    14,   180,   144,    92,   192,    85,    31,   100,
     150,   151,   152,    72,    89,   584,   180,    89,   316,    89,
     197,   274,   293,   534,   201,    77,   279,    85,   539,   193,
     170,    18,   189,   197,    71,   175,   176,   214,   215,   216,
      72,   431,   215,   329,   408,   153,   197,    30,   188,   413,
     321,   103,   481,    87,    86,    86,   220,    89,   487,   570,
      91,    93,    45,    48,    49,    86,   206,   207,   208,    73,
      91,    73,    76,   450,    76,    73,    85,   217,    76,    66,
      73,   221,    86,    76,    86,    91,    86,    50,    79,    86,
      81,    91,   183,    86,    91,   268,    86,    85,    85,   437,
     438,    91,   242,   243,   244,   245,    85,   247,   248,   273,
     250,   219,    85,   253,    85,   255,   256,   257,   258,   259,
     260,   261,   262,   263,   264,   265,   266,   267,    85,   120,
     270,   271,   272,    85,   274,   364,    85,    89,   246,   279,
     304,    15,   492,    85,   534,   458,    85,    89,     3,   539,
      15,     6,    90,    91,    28,    85,    85,    91,    89,    91,
     268,    85,   153,    28,    38,   273,     6,   396,    42,    43,
      15,    93,    76,    38,    83,   315,    91,   317,    85,    84,
     570,   494,   532,    28,    90,   498,    41,    61,    91,   180,
      69,    93,   300,    38,    68,    71,    61,   468,   189,    69,
     191,   508,   193,    25,    86,    76,   197,   416,    63,    83,
      58,   561,    58,    87,    37,    90,    61,   357,    83,   359,
     360,    64,    87,    45,   215,   365,   455,    86,   219,   220,
      52,    64,    68,    30,    31,   375,    86,    34,    83,    15,
     380,    90,    87,    65,    86,    86,   386,    69,   412,    46,
      87,   564,    28,    87,    86,   246,   364,   543,   422,    56,
      57,    58,    38,    72,    94,    85,    42,    43,    49,    14,
     410,   584,    69,    15,    93,    93,    24,   268,    60,    93,
     420,    86,   273,   423,    76,    61,    93,    74,   396,    93,
      37,    44,    68,    86,    77,    84,     9,   437,   438,   439,
     440,   441,    15,    91,   412,    14,   479,    83,    84,   300,
      94,    87,    86,   304,   422,    28,    14,   457,    94,    84,
     460,   461,    42,   463,     3,    38,    15,    84,    15,    42,
      43,   508,   216,   423,   420,   475,   508,    89,    51,    28,
     480,   586,   482,   586,   484,    88,   410,   455,    61,    38,
     458,   554,    88,    42,    43,   242,    15,   270,   104,   180,
     204,   200,    75,    76,    77,    78,    79,    80,   303,    28,
      83,   479,    61,   364,    87,   515,   201,   517,   518,    38,
     157,   545,   475,    42,    43,   479,   494,   304,   316,   529,
     498,    80,   209,    25,    83,   458,   173,   174,    87,    -1,
     540,   541,    61,    -1,   544,   396,   546,    -1,    -1,    68,
      -1,    -1,    -1,    45,   554,    -1,    -1,    -1,    -1,    -1,
      52,   412,    -1,    -1,    83,    57,    -1,    15,    87,    -1,
      -1,   422,   209,    65,    -1,    -1,    -1,    69,    -1,   579,
      28,   218,    -1,    -1,    -1,   222,    -1,   224,    -1,    -1,
      38,   228,   592,    -1,    42,    43,   564,    -1,    -1,    -1,
      -1,   601,    15,    -1,   455,    -1,    -1,   458,    -1,    -1,
      -1,    -1,    -1,    61,    -1,    28,   584,     9,    -1,    11,
      12,    13,    -1,    15,    -1,    38,    -1,    19,   479,    42,
      43,    -1,   269,    -1,    -1,    83,    28,    -1,    -1,    87,
      -1,   278,    -1,   494,    -1,   282,    38,   498,    61,    -1,
      42,    43,    -1,   290,    -1,    -1,    -1,    -1,    -1,    51,
      -1,    53,    -1,    -1,    77,    78,    79,    80,    -1,    61,
      83,    -1,    -1,    -1,    87,   312,   313,   314,    70,    -1,
      72,    73,    74,    75,    76,    77,    78,    79,    80,    -1,
      -1,    83,    84,    -1,   545,    87,    -1,    15,    -1,   336,
      -1,    -1,    94,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      28,    -1,    -1,   564,    -1,    -1,    -1,    -1,    -1,   356,
      38,    -1,    -1,    -1,    42,    43,    -1,    -1,    -1,    -1,
     367,   368,   369,   584,    -1,    -1,   373,   374,    -1,   376,
      -1,    -1,   379,    61,   381,   382,   383,   384,   385,    -1,
     387,   388,   389,   390,   391,   392,    -1,   394,   395,    -1,
      -1,    -1,    -1,    -1,    -1,    83,   403,   404,    -1,    87,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,     9,
      -1,    11,    12,    13,    -1,    15,    -1,    -1,    15,    19,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    28,    -1,
      -1,    28,    -1,    -1,    -1,    -1,   443,    -1,    38,    -1,
      -1,    38,    42,    43,    -1,    42,    43,    -1,    -1,    -1,
      -1,    51,    -1,    53,    -1,   462,    -1,   464,   465,    -1,
     467,    61,    -1,   470,    61,   472,   473,    -1,    -1,    -1,
      70,    68,    72,    73,    74,    75,    76,    77,    78,    79,
      80,    -1,    -1,    83,    -1,    -1,    83,    87,    -1,    -1,
      87,    -1,    -1,     9,    94,    -1,   503,   504,   505,    15,
      -1,    15,    -1,   510,    -1,   512,   513,   514,    -1,    -1,
      -1,    -1,    28,   520,    28,    -1,   523,    -1,    -1,    -1,
     527,   528,    38,    -1,    38,    -1,    42,    43,    42,    43,
      -1,    -1,    -1,    -1,    -1,    51,    -1,    -1,    -1,    -1,
      -1,   548,   549,   550,    -1,    61,    -1,    61,    -1,    -1,
      -1,    -1,    -1,   560,    68,    -1,    -1,    -1,    -1,    -1,
      -1,    77,    78,    79,    80,   572,   573,    83,   575,    83,
     577,    87,    -1,    87,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,     6,    -1,   594,    -1,    -1,
      -1,    -1,   599,    -1,    -1,   602,    17,    18,    19,    20,
      21,    22,    23,    24,    25,    26,    27,    28,    29,    30,
      31,    32,    33,    34,    35,    36,    37,    38,    39,    40,
      41,    42,    43,    44,    45,    46,    47,    48,    49,    50,
      51,    52,    53,    54,    55,    56,    57,    58,    59,    60,
      61,    62,    63,    64,    -1,    66,    67,    68,    69,    70,
      71,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,     3,
       4,     5,     6,     7,    -1,     9,    -1,    -1,    -1,    -1,
      -1,    -1,    93,    17,    18,    19,    20,    21,    22,    23,
      24,    25,    26,    27,    28,    29,    30,    31,    32,    33,
      34,    35,    36,    -1,    38,    39,    40,    41,    42,    43,
      44,    45,    46,    47,    48,    49,    50,    51,    52,    53,
      54,    55,    56,    57,    58,    59,    60,    61,    62,    63,
      64,    -1,    66,    67,    68,    69,    70,    71,    -1,    -1,
      -1,    -1,    76,    77,     3,     4,     5,     6,     7,    83,
       9,    85,    86,    -1,    -1,    89,    -1,    -1,    17,    18,
      19,    20,    21,    22,    23,    24,    25,    26,    27,    28,
      29,    30,    31,    32,    33,    34,    35,    36,    -1,    38,
      39,    40,    41,    42,    43,    44,    45,    46,    47,    48,
      49,    50,    51,    52,    53,    54,    55,    56,    57,    58,
      59,    60,    61,    62,    63,    64,    -1,    66,    67,    68,
      69,    70,    71,    -1,    -1,    -1,    -1,    76,    77,     3,
       4,     5,     6,     7,    83,     9,    85,    86,    -1,    -1,
      89,    -1,    -1,    17,    18,    19,    20,    21,    22,    23,
      24,    25,    26,    27,    28,    29,    30,    31,    32,    33,
      34,    35,    36,    -1,    38,    39,    40,    41,    42,    43,
      44,    45,    46,    47,    48,    49,    50,    51,    52,    53,
      54,    55,    56,    57,    58,    59,    60,    61,    62,    63,
      64,    -1,    66,    67,    68,    69,    70,    71,    -1,    -1,
      -1,    -1,    76,    77,     3,     4,     5,     6,     7,    83,
       9,    85,    -1,    -1,    -1,    89,    -1,    -1,    17,    18,
      19,    20,    21,    22,    23,    24,    25,    26,    27,    28,
      29,    30,    31,    32,    33,    34,    35,    36,    -1,    38,
      39,    40,    41,    42,    43,    44,    45,    46,    47,    48,
      49,    50,    51,    52,    53,    54,    55,    56,    57,    58,
      59,    60,    61,    62,    63,    64,    -1,    66,    67,    68,
      69,    70,    71,    -1,    -1,    -1,    -1,    76,    77,     3,
       4,     5,     6,     7,    83,     9,    85,    -1,    -1,    -1,
      89,    -1,    -1,    17,    18,    19,    20,    21,    22,    23,
      24,    25,    26,    27,    28,    29,    30,    31,    32,    33,
      34,    35,    36,    -1,    38,    39,    40,    41,    42,    43,
      44,    45,    46,    47,    48,    49,    50,    51,    52,    53,
      54,    55,    56,    57,    58,    59,    60,    61,    62,    63,
      64,    -1,    66,    67,    68,    69,    70,    71,    -1,    -1,
      74,    -1,    76,    -1,     3,     4,     5,     6,     7,    83,
       9,    85,    -1,    -1,    -1,    89,    -1,    -1,    17,    18,
      19,    20,    21,    22,    23,    24,    25,    26,    27,    28,
      29,    30,    31,    32,    33,    34,    35,    36,    -1,    38,
      39,    40,    41,    42,    43,    44,    45,    46,    47,    48,
      49,    50,    51,    52,    53,    54,    55,    56,    57,    58,
      59,    60,    61,    62,    63,    64,    -1,    66,    67,    68,
      69,    70,    71,    -1,    -1,    -1,    -1,    76,    77,     3,
       4,     5,     6,     7,    83,     9,    85,    -1,    -1,    -1,
      89,    -1,    -1,    17,    18,    19,    20,    21,    22,    23,
      24,    25,    26,    27,    28,    29,    30,    31,    32,    33,
      34,    35,    36,    -1,    38,    39,    40,    41,    42,    43,
      44,    45,    46,    47,    48,    49,    50,    51,    52,    53,
      54,    55,    56,    57,    58,    59,    60,    61,    62,    63,
      64,    -1,    66,    67,    68,    69,    70,    71,    -1,    -1,
      -1,    -1,    76,    -1,     3,     4,     5,     6,     7,    83,
       9,    85,    -1,    -1,    -1,    89,    -1,    -1,    17,    18,
      19,    20,    21,    22,    23,    24,    25,    26,    27,    28,
      29,    30,    31,    32,    33,    34,    35,    36,    -1,    38,
      39,    40,    41,    42,    43,    44,    45,    46,    47,    48,
      49,    50,    51,    52,    53,    54,    55,    56,    57,    58,
      59,    60,    61,    62,    63,    64,    -1,    66,    67,    68,
      69,    70,    71,    -1,    -1,    -1,    -1,    76,    -1,     3,
       4,     5,     6,     7,    83,     9,    85,    -1,    -1,    -1,
      89,    -1,    -1,    17,    18,    19,    20,    21,    22,    23,
      24,    25,    26,    27,    28,    29,    30,    31,    32,    33,
      34,    35,    36,    -1,    38,    39,    40,    41,    42,    43,
      44,    45,    46,    47,    48,    49,    50,    51,    52,    53,
      54,    55,    56,    57,    58,    59,    60,    61,    62,    63,
      64,    -1,    66,    67,    68,    69,    70,    71,    -1,    -1,
      -1,    -1,    76,    -1,    -1,     6,    -1,    -1,    -1,    83,
      -1,    85,    -1,    -1,    -1,    89,    17,    18,    19,    20,
      21,    22,    23,    24,    25,    26,    27,    28,    29,    30,
      31,    32,    33,    34,    35,    36,    -1,    38,    39,    40,
      -1,    42,    43,    44,    45,    46,    47,    48,    -1,    50,
      51,    52,    53,    54,    55,    56,    57,    58,    59,    60,
      61,    62,    -1,    64,    -1,    66,    67,    68,    69,    70,
      71,     9,    -1,    11,    12,    13,    -1,    15,    -1,    -1,
      -1,    19,    -1,    -1,    -1,    -1,    -1,    -1,    89,    25,
      28,    -1,    -1,    -1,    30,    31,    -1,    -1,    34,    -1,
      38,    -1,    -1,    -1,    42,    43,    -1,    -1,    -1,    45,
      46,    -1,    -1,    51,    -1,    53,    52,    -1,    -1,    -1,
      56,    -1,    58,    61,    -1,    -1,    -1,    -1,    -1,    65,
      -1,    -1,    70,    -1,    72,    73,    74,    75,    76,    77,
      78,    79,    80,     6,    -1,    83,    -1,    -1,    -1,    87,
      -1,    -1,    -1,    91,    17,    18,    19,    20,    21,    22,
      23,    24,    25,    26,    27,    28,    29,    30,    31,    32,
      33,    34,    35,    36,    37,    38,    39,    40,    41,    42,
      43,    44,    45,    46,    47,    48,    49,    50,    51,    52,
      53,    54,    55,    56,    57,    58,    59,    60,    61,    62,
      63,    64,    -1,    66,    67,    68,    69,    70,    71,     9,
      -1,    11,    12,    13,    -1,    15,    -1,    -1,    -1,    19,
      -1,    -1,    22,    23,    87,    -1,    -1,    -1,    28,    -1,
      -1,    -1,    32,    33,    -1,    -1,    -1,    -1,    38,    -1,
      -1,    -1,    42,    43,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    51,     9,    53,    11,    12,    13,    -1,    15,    16,
      -1,    61,    19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      70,    28,    72,    73,    74,    75,    76,    77,    78,    79,
      80,    38,    -1,    83,    -1,    42,    43,    87,    -1,    -1,
      -1,    -1,    -1,    -1,    51,     9,    53,    11,    12,    13,
      -1,    15,    -1,    -1,    61,    19,    -1,    21,    -1,    -1,
      -1,    -1,    -1,    70,    28,    72,    73,    74,    75,    76,
      77,    78,    79,    80,    38,    -1,    83,    -1,    42,    43,
      87,    -1,    -1,    -1,    -1,    -1,    -1,    51,     9,    53,
      11,    12,    13,    -1,    15,    -1,    -1,    61,    19,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    70,    28,    72,    73,
      74,    75,    76,    77,    78,    79,    80,    38,    -1,    83,
      -1,    42,    43,    87,    -1,    -1,    -1,    -1,    -1,    -1,
      51,     9,    53,    11,    12,    13,    -1,    15,    -1,    -1,
      61,    19,    -1,    -1,    -1,    -1,    67,    -1,    -1,    70,
      28,    72,    73,    74,    75,    76,    77,    78,    79,    80,
      38,    -1,    83,    -1,    42,    43,    87,    -1,    -1,    -1,
      -1,    -1,    -1,    51,    -1,    53,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    61,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    70,    -1,    72,    73,    74,    75,    76,    77,
      78,    79,    80,    -1,    -1,    83,    -1,    -1,    86,    87,
       9,    -1,    11,    12,    13,    -1,    15,    -1,    -1,    -1,
      19,    -1,    21,    -1,    -1,    -1,    -1,    -1,    -1,    28,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    38,
      -1,    -1,    -1,    42,    43,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    51,     9,    53,    11,    12,    13,    -1,    15,
      -1,    -1,    61,    19,    -1,    21,    -1,    -1,    -1,    -1,
      -1,    70,    28,    72,    73,    74,    75,    76,    77,    78,
      79,    80,    38,    -1,    83,    -1,    42,    43,    87,    -1,
      -1,    -1,    -1,    -1,    -1,    51,     9,    53,    11,    12,
      13,    -1,    15,    -1,    -1,    61,    19,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    70,    28,    72,    73,    74,    75,
      76,    77,    78,    79,    80,    38,    -1,    83,    -1,    42,
      43,    87,    -1,    -1,    -1,    -1,    -1,    -1,    51,    -1,
      53,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    61,    62,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,    -1,    72,
      73,    74,    75,    76,    77,    78,    79,    80,    -1,     9,
      83,    11,    12,    13,    87,    15,    -1,    -1,    -1,    19,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    28,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    38,    -1,
      -1,    -1,    42,    43,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    51,     9,    53,    11,    12,    13,    -1,    15,    16,
      -1,    61,    19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      70,    28,    72,    73,    74,    75,    76,    77,    78,    79,
      80,    38,    -1,    83,    84,    42,    43,    87,    -1,    -1,
      -1,    -1,    -1,    -1,    51,     9,    53,    11,    12,    13,
      -1,    15,    -1,    -1,    61,    19,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    70,    28,    72,    73,    74,    75,    76,
      77,    78,    79,    80,    38,    -1,    83,    -1,    42,    43,
      87,    -1,    -1,    -1,    -1,    -1,    -1,    51,     9,    53,
      11,    12,    13,    -1,    15,    -1,    -1,    61,    19,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    70,    28,    72,    73,
      74,    75,    76,    77,    78,    79,    80,    38,    -1,    83,
      84,    42,    43,    87,    -1,    -1,    -1,    -1,    -1,    -1,
      51,     9,    53,    11,    12,    13,    -1,    15,    -1,    -1,
      61,    19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,
      28,    72,    73,    74,    75,    76,    77,    78,    79,    80,
      38,    -1,    83,    84,    42,    43,    87,    -1,    -1,    -1,
      -1,    -1,    -1,    51,    -1,    53,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    61,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    70,    -1,    72,    73,    74,    75,    76,    77,
      78,    79,    80,    -1,    -1,    83,    -1,    -1,    86,    87,
       9,    -1,    11,    12,    13,    -1,    15,    -1,    -1,    -1,
      19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    28,
      -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    38,
      -1,    -1,    -1,    42,    43,    -1,    -1,    -1,    -1,    -1,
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
      -1,    51,     9,    53,    11,    12,    13,    -1,    15,    -1,
      -1,    61,    19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      70,    28,    72,    73,    74,    75,    76,    77,    78,    79,
      80,    38,    -1,    83,    -1,    42,    43,    87,    -1,    -1,
      -1,    -1,    -1,    -1,    51,     9,    53,    11,    12,    13,
      -1,    15,    -1,    -1,    61,    19,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    70,    28,    72,    73,    74,    75,    76,
      77,    78,    79,    80,    38,    -1,    83,    -1,    42,    43,
      87,    -1,    -1,    -1,    -1,    -1,    -1,    51,     9,    53,
      11,    12,    13,    -1,    15,    -1,    -1,    61,    19,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    70,    28,    72,    73,
      74,    75,    76,    77,    78,    79,    80,    38,    -1,    83,
      -1,    42,    43,    87,    -1,    -1,    -1,    -1,    -1,    -1,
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
       9,    -1,    11,    12,    13,    -1,    15,    -1,    -1,    61,
      19,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    70,    28,
      72,    73,    74,    75,    76,    77,    78,    79,    80,    38,
      -1,    83,    -1,    42,    43,    87,    -1,    -1,    -1,    -1,
      -1,    -1,    51,     9,    -1,    11,    12,    13,    -1,    15,
      -1,    -1,    61,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    28,    72,    73,    74,    75,    76,    77,    78,
      79,    80,    38,    -1,    83,    -1,    42,    43,    87,    -1,
      -1,    -1,    -1,    -1,    -1,    51,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    61,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    -1,    72,    73,    74,    75,
      76,    77,    78,    79,    80,    -1,    -1,    83,    -1,     6,
      -1,    87,     9,    -1,    11,    12,    13,    -1,    -1,    -1,
      17,    18,    19,    20,    21,    22,    23,    24,    25,    26,
      27,    28,    29,    30,    31,    32,    33,    34,    35,    36,
      37,    38,    39,    40,    41,    42,    43,    44,    45,    46,
      47,    48,    49,    50,    51,    52,    53,    54,    55,    56,
      57,    58,    59,    60,    61,    62,    63,    64,    -1,    66,
      67,    68,    69,    70,    71,    72,    73,    74,    75,    76,
      77,    78,    79,    80,     6,    -1,    -1,    -1,    -1,    -1,
      -1,    -1,    -1,    -1,    -1,    17,    18,    19,    20,    21,
      22,    23,    24,    25,    26,    27,    28,    29,    30,    31,
      32,    33,    34,    35,    36,    37,    38,    39,    40,    41,
      42,    43,    44,    45,    46,    47,    48,    49,    50,    51,
      52,    53,    54,    55,    56,    57,    58,    59,    60,    61,
      62,    63,    64,    -1,    66,    67,    68,    69,    70,    71,
       6,    -1,    -1,    -1,    -1,    77,    -1,    -1,    -1,    -1,
      -1,    17,    18,    19,    20,    21,    22,    23,    24,    25,
      26,    27,    28,    29,    30,    31,    32,    33,    34,    35,
      36,    37,    38,    39,    40,    41,    42,    43,    44,    45,
      46,    47,    48,    49,    50,    51,    52,    53,    54,    55,
      56,    57,    58,    59,    60,    61,    62,    63,    64,     6,
      66,    67,    68,    69,    70,    71,    -1,    -1,    -1,    -1,
      17,    18,    19,    20,    21,    22,    23,    24,    25,    26,
      27,    28,    29,    30,    31,    32,    33,    34,    35,    36,
      -1,    38,    39,    40,    -1,    42,    43,    44,    45,    46,
      47,    48,    -1,    50,    51,    52,    53,    54,    55,    56,
      57,    58,    59,    60,    61,    62,     6,    64,    -1,    66,
      67,    68,    69,    70,    71,    -1,    -1,    17,    18,    19,
      20,    21,    22,    23,    24,    25,    26,    27,    28,    29,
      30,    31,    32,    33,    34,    35,    36,    -1,    38,    39,
      40,    -1,    42,    43,    44,    45,    46,    47,    48,    -1,
      50,    51,    52,    53,    54,    55,    56,    57,    58,    59,
      60,    61,    62,    -1,    64,    -1,    66,    67,    68,    69,
      70,    71
};

/* YYSTOS[STATE-NUM] -- The symbol kind of the accessing symbol of
   state STATE-NUM.  */
static const yytype_uint8 yystos[] =
{
       0,    40,    96,    97,   103,   104,    18,    66,    85,    97,
       0,    64,    92,   101,   105,   106,    66,    97,    97,     6,
      17,    18,    19,    20,    21,    22,    23,    24,    25,    26,
      27,    28,    29,    30,    31,    32,    33,    34,    35,    36,
      38,    39,    40,    42,    43,    44,    45,    46,    47,    48,
      50,    51,    52,    53,    54,    55,    56,    57,    58,    59,
      60,    61,    62,    64,    66,    67,    68,    69,    70,    71,
     149,   150,   151,   207,   101,    17,    35,   102,    25,    30,
      34,    46,    52,    56,    58,    65,    98,   107,   108,   109,
     110,   132,   133,   134,   135,   136,   139,   142,   143,   144,
      97,   101,   101,    86,    91,     3,     6,    41,    63,   152,
      97,     6,    89,   171,   190,   191,   193,   198,   207,     6,
      85,   153,   154,   155,   156,   157,   158,   159,   193,   198,
     155,     3,     4,     5,     7,     9,    17,    20,    26,    27,
      29,    39,    41,    47,    48,    49,    51,    55,    59,    63,
      76,    83,    85,    89,   140,   141,   156,   166,   170,   171,
     172,   173,   176,   177,   178,   181,   184,   185,   186,   190,
     206,   137,   138,   166,   166,    57,    69,   122,   131,   110,
      45,    31,   101,    97,   150,   112,   114,   116,    71,    87,
      85,    87,    85,    85,   158,   193,   195,    91,    73,    76,
     160,    72,    50,   145,   146,   147,    85,    85,    67,   166,
     187,   188,    85,    85,    89,    85,    89,    85,   166,    85,
      85,    85,   166,   156,   166,   168,   169,   158,   166,   193,
      37,    41,    49,    63,   179,   180,   192,   198,   199,   200,
     207,   208,    91,    11,    12,    13,    15,    19,    28,    38,
      42,    43,    51,    53,    61,    70,    72,    73,    74,    75,
      76,    77,    78,    79,    80,    83,    87,   206,    89,   166,
      91,    16,    72,    21,    35,    77,   123,   124,   166,    35,
     123,   153,   166,   168,   101,    64,    90,   106,    99,   100,
     166,   171,   198,    35,    77,    86,   168,   198,   158,    86,
      93,   164,   155,    76,    83,   163,   159,     6,   154,    30,
      45,   147,   166,   166,   166,    67,   187,    36,   188,   189,
     168,    35,    77,    86,   168,   111,   112,   113,   115,   116,
     156,   174,   156,   175,   190,   111,   166,     9,    11,    12,
      13,    72,    73,    74,    75,    76,    77,    78,    79,    80,
     198,   199,   203,   204,   205,   193,   166,    68,   148,    42,
      91,    84,    86,    90,    91,    93,   141,   166,   166,   166,
     197,   199,   201,   166,   166,    69,   166,    48,    49,   166,
      69,   166,   166,   166,   166,   166,    74,   166,   166,   166,
     166,   166,   166,   167,   166,   166,    87,   182,   183,   190,
     192,   198,   138,   166,   166,   193,   194,   207,   123,    54,
      91,   125,    21,   123,   125,   148,   102,    98,   122,   131,
      91,   148,    21,    71,   168,    86,    86,    86,   196,   199,
       7,    72,   165,   178,   163,   195,    76,    58,    58,    42,
      42,    62,   189,   166,    37,    86,   168,    86,    86,    90,
      64,   106,   148,    86,    86,    87,    90,    42,    87,    86,
      72,    42,   166,    94,   166,   166,   192,   166,    85,   202,
     166,    49,   166,   166,    84,    14,    77,   192,    90,    91,
      93,   125,    24,   124,    60,   129,   194,   125,   129,   112,
     100,   194,    99,    86,    93,   165,    86,    76,    93,   161,
      74,   137,   137,   166,   166,   166,    37,    86,   102,   192,
     166,   203,   166,   166,   166,    68,    84,    94,    93,   168,
     166,   167,   183,   166,   129,   126,   127,   166,   166,    44,
     130,   129,   130,   148,   196,    86,   162,   196,    77,   117,
      68,    68,   113,   116,    68,    91,    68,    84,   166,   166,
     166,    86,    84,   130,    91,    22,    23,    32,    33,   128,
     166,   130,   148,   165,    94,     3,   118,   119,   120,   121,
      72,   165,   166,   166,   106,   166,   193,   166,    84,    94,
      84,   127,   148,    86,    93,   196,    14,   165,    84,    86,
      86,    86,    42,    86,   166,   196,   119,   120,    84,   166,
      84,    94,   166,    86
};

/* YYR1[RULE-NUM] -- Symbol kind of the left-hand side of rule RULE-NUM.  */
static const yytype_uint8 yyr1[] =
{
       0,    95,    96,    96,    96,    96,    96,    96,    97,    97,
      98,    98,    98,    98,    98,    99,    99,   100,   100,   101,
     101,   102,   102,   102,   103,   104,   104,   105,   105,   105,
     106,   106,   107,   107,   107,   108,   108,   109,   109,   110,
     110,   110,   110,   110,   111,   111,   112,   112,   113,   113,
     114,   115,   115,   116,   116,   117,   117,   118,   118,   118,
     119,   120,   120,   121,   122,   122,   123,   123,   124,   124,
     124,   125,   125,   126,   126,   127,   128,   128,   128,   128,
     128,   129,   129,   130,   130,   131,   131,   132,   133,   133,
     134,   135,   136,   137,   137,   138,   138,   139,   140,   140,
     141,   142,   143,   143,   144,   145,   145,   146,   146,   147,
     147,   148,   148,   149,   149,   150,   151,   151,   152,   152,
     152,   152,   152,   153,   153,   154,   154,   155,   155,   156,
     157,   157,   158,   158,   159,   159,   159,   160,   160,   160,
     161,   161,   162,   162,   162,   163,   163,   163,   164,   164,
     165,   165,   165,   166,   166,   166,   166,   166,   166,   166,
     166,   166,   166,   166,   166,   166,   166,   166,   166,   166,
     166,   166,   166,   166,   166,   166,   166,   166,   166,   166,
     166,   166,   166,   166,   167,   167,   168,   168,   169,   169,
     170,   170,   171,   171,   171,   171,   172,   172,   172,   172,
     172,   172,   172,   172,   172,   172,   172,   172,   173,   173,
     174,   175,   176,   176,   176,   176,   176,   176,   176,   176,
     177,   177,   177,   177,   177,   177,   177,   177,   177,   177,
     178,   179,   179,   180,   180,   181,   182,   182,   183,   183,
     183,   183,   184,   185,   185,   185,   185,   185,   186,   186,
     187,   187,   188,   189,   189,   190,   191,   191,   192,   193,
     194,   194,   195,   195,   196,   197,   198,   199,   199,   200,
     200,   201,   202,   202,   203,   203,   203,   204,   204,   205,
     205,   205,   205,   205,   205,   205,   205,   205,   205,   205,
     205,   206,   206,   207,   207,   207,   207,   207,   207,   207,
     207,   207,   207,   207,   207,   207,   207,   207,   207,   207,
     207,   207,   207,   207,   207,   207,   207,   207,   207,   207,
     207,   207,   207,   207,   207,   207,   207,   207,   207,   207,
     207,   207,   207,   207,   207,   207,   207,   207,   207,   207,
     207,   207,   207,   208,   208,   208,   208
};

/* YYR2[RULE-NUM] -- Number of symbols on the right-hand side of rule RULE-NUM.  */
static const yytype_int8 yyr2[] =
{
       0,     2,     2,     3,     4,     4,     5,     6,     1,     4,
       4,     2,     4,     5,     7,     1,     3,     3,     1,     0,
       1,     1,     1,     0,     2,     0,     4,     2,     3,     2,
       0,     2,     1,     1,     1,     0,     1,     1,     2,     1,
       1,     1,     1,     1,     1,     1,     1,     4,     1,     4,
       3,     2,     1,     0,     3,     2,     0,     1,     3,     0,
       1,     1,     0,     1,     6,     5,     1,     3,     3,     1,
       1,     0,     3,     1,     3,     2,     0,     1,     1,     1,
       1,     0,     2,     0,     2,     7,     6,     4,     1,     0,
       4,     2,     2,     1,     3,     3,     3,     2,     1,     3,
       1,     3,     1,     0,     3,     0,     1,     1,     2,     4,
       4,     0,     2,     1,     3,     2,     1,     1,     1,     1,
       1,     1,     0,     1,     3,     1,     4,     1,     3,     1,
       1,     3,     1,     3,     5,     8,     6,     3,     4,     4,
       0,     2,     1,     3,     4,     6,     7,     0,     0,     2,
       0,     1,     1,     3,     3,     3,     2,     3,     3,     3,
       3,     3,     3,     3,     2,     3,     3,     3,     3,     3,
       3,     3,     3,     4,     2,     4,     4,     3,     4,     6,
       3,     4,     3,     1,     0,     1,     1,     3,     0,     1,
       1,     1,     3,     4,     4,     5,     4,     4,     4,     3,
       4,     5,     4,     8,     8,     8,     8,    12,     4,     4,
       2,     3,     1,     1,     3,     1,     1,     1,     1,     1,
       1,     1,     1,     1,     1,     1,     1,     1,     1,     1,
       3,     0,     1,     3,     5,     4,     1,     3,     2,     1,
       3,     2,     3,     6,     5,     7,     7,     9,     5,     4,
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
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     2,     1,     0,     0,     0,     0,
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
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
      15,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,    17,     0,     0,    19,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     9,     0,     0,    11,     1,     0,     0,     3,     0,
       0,     0,     0,     0,    13,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     5,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     7,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0
};

/* YYCONFL[I] -- lists of conflicting rule numbers, each terminated by
   0, pointed into by YYCONFLP.  */
static const short yyconfl[] =
{
       0,   130,     0,   130,     0,   262,     0,   262,     0,   130,
       0,   130,     0,   130,     0,   263,     0,   263,     0,   263,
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
  "ACCESS_PATH", "'{'", "'}'", "','", "';'", "':'", "'|'", "$accept",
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
  "utility_option_arg", "pattern", "pgadj_path", "path", "anonymous_path",
  "simple_path_opt_parens", "simple_path", "path_node",
  "path_relationship", "rel_types_opt", "rel_types",
  "path_relationship_body", "label_opt", "properties_opt", "expr",
  "expr_opt", "expr_list", "expr_list_opt", "expr_func", "expr_func_norm",
  "expr_func_subexpr", "expr_subquery", "subquery_pattern",
  "property_value", "expr_atom", "expr_literal", "map",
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
#line 343 "grammar/cypher_gram.y"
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
             * Throw syntax error in this case. pgadj leaves YYEMPTY to the
             * start rule so that one final semicolon is valid.
             */
            if (yychar != YYEMPTY && yychar != YYEOF)
            {
                yyerror(&yylloc, scanner, extra, "syntax error");
            }

            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = NULL;
        }
#line 2956 "generated/cypher_gram.c"
    break;

  case 3: /* stmt: EXPLAIN cypher_stmt semicolon_opt  */
#line 367 "grammar/cypher_gram.y"
        {
            if (yychar != YYEMPTY && yychar != YYEOF)
            {
                yyerror(&yylloc, scanner, extra, "syntax error");
            }
            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = (Node *)make_explain_stmt(NIL);
        }
#line 2969 "generated/cypher_gram.c"
    break;

  case 4: /* stmt: EXPLAIN VERBOSE cypher_stmt semicolon_opt  */
#line 376 "grammar/cypher_gram.y"
        {
            if (yychar != YYEMPTY && yychar != YYEOF)
            {
                yyerror(&yylloc, scanner, extra, "syntax error");
            }
            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = (Node *)make_explain_stmt(
                list_make1(makeDefElem("verbose", NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc))));
        }
#line 2983 "generated/cypher_gram.c"
    break;

  case 5: /* stmt: EXPLAIN ANALYZE cypher_stmt semicolon_opt  */
#line 386 "grammar/cypher_gram.y"
        {
            if (yychar != YYEMPTY && yychar != YYEOF)
            {
                yyerror(&yylloc, scanner, extra, "syntax error");
            }
            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = (Node *)make_explain_stmt(
                list_make1(makeDefElem("analyze", NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc))));
        }
#line 2997 "generated/cypher_gram.c"
    break;

  case 6: /* stmt: EXPLAIN ANALYZE VERBOSE cypher_stmt semicolon_opt  */
#line 396 "grammar/cypher_gram.y"
        {
            if (yychar != YYEMPTY && yychar != YYEOF)
                yyerror(&yylloc, scanner, extra, "syntax error");
            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = (Node *)make_explain_stmt(
                list_make2(makeDefElem("analyze", NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc)),
                          makeDefElem("verbose", NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc))));
        }
#line 3010 "generated/cypher_gram.c"
    break;

  case 7: /* stmt: EXPLAIN '(' utility_option_list ')' cypher_stmt semicolon_opt  */
#line 405 "grammar/cypher_gram.y"
        {
            if (yychar != YYEMPTY && yychar != YYEOF)
            {
                yyerror(&yylloc, scanner, extra, "syntax error");
            }
            extra->result = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            extra->extra = (Node *)make_explain_stmt((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list));
        }
#line 3023 "generated/cypher_gram.c"
    break;

  case 8: /* cypher_stmt: single_query  */
#line 417 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3031 "generated/cypher_gram.c"
    break;

  case 9: /* cypher_stmt: cypher_stmt UNION all_or_distinct cypher_stmt  */
#line 421 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1(make_set_op(SETOP_UNION, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.boolean), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list)));
        }
#line 3039 "generated/cypher_gram.c"
    break;

  case 10: /* call_stmt: CALL '{' subquery_stmt_with_return '}'  */
#line 428 "grammar/cypher_gram.y"
        {
            /* A read-only subquery in clause position. Binding decides
             * whether the enclosing scope supports correlations. */
            cypher_sub_query *n = make_ag_node(cypher_sub_query);
            n->query = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            ((*yyvalp).node) = (Node *)n;
        }
#line 3051 "generated/cypher_gram.c"
    break;

  case 11: /* call_stmt: CALL expr_func_norm  */
#line 436 "grammar/cypher_gram.y"
        {
            cypher_call *n = make_ag_node(cypher_call);
            n->funccall = castNode (FuncCall, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));

            ((*yyvalp).node) = (Node *)n;
        }
#line 3062 "generated/cypher_gram.c"
    break;

  case 12: /* call_stmt: CALL expr_var '.' expr_func_norm  */
#line 443 "grammar/cypher_gram.y"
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
#line 3096 "generated/cypher_gram.c"
    break;

  case 13: /* call_stmt: CALL expr_func_norm YIELD yield_item_list where_opt  */
#line 473 "grammar/cypher_gram.y"
        {
            cypher_call *n = make_ag_node(cypher_call);
            n->funccall = castNode (FuncCall, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node));
            n->yield_items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            n->where = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            ((*yyvalp).node) = (Node *)n;
        }
#line 3108 "generated/cypher_gram.c"
    break;

  case 14: /* call_stmt: CALL expr_var '.' expr_func_norm YIELD yield_item_list where_opt  */
#line 481 "grammar/cypher_gram.y"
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
#line 3144 "generated/cypher_gram.c"
    break;

  case 15: /* yield_item_list: yield_item  */
#line 516 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3152 "generated/cypher_gram.c"
    break;

  case 16: /* yield_item_list: yield_item_list ',' yield_item  */
#line 520 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3160 "generated/cypher_gram.c"
    break;

  case 17: /* yield_item: expr AS var_name_alias  */
#line 527 "grammar/cypher_gram.y"
        {
            ResTarget *n;

            n = makeNode(ResTarget);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            n->indirection = NIL;
            n->val = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3176 "generated/cypher_gram.c"
    break;

  case 18: /* yield_item: expr  */
#line 539 "grammar/cypher_gram.y"
        {
            ResTarget *n;

            n = makeNode(ResTarget);
            n->name = NULL;
            n->indirection = NIL;
            n->val = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3192 "generated/cypher_gram.c"
    break;

  case 21: /* all_or_distinct: ALL  */
#line 559 "grammar/cypher_gram.y"
    {
        ((*yyvalp).boolean) = true;
    }
#line 3200 "generated/cypher_gram.c"
    break;

  case 22: /* all_or_distinct: DISTINCT  */
#line 563 "grammar/cypher_gram.y"
    {
        ((*yyvalp).boolean) = false;
    }
#line 3208 "generated/cypher_gram.c"
    break;

  case 23: /* all_or_distinct: %empty  */
#line 567 "grammar/cypher_gram.y"
    {
        ((*yyvalp).boolean) = false;
    }
#line 3216 "generated/cypher_gram.c"
    break;

  case 24: /* single_query: query_part_init query_part_last  */
#line 579 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list));
        }
#line 3224 "generated/cypher_gram.c"
    break;

  case 25: /* query_part_init: %empty  */
#line 586 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 3232 "generated/cypher_gram.c"
    break;

  case 26: /* query_part_init: query_part_init reading_clause_list updating_clause_list_0 with  */
#line 590 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend(list_concat(list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3240 "generated/cypher_gram.c"
    break;

  case 27: /* query_part_last: reading_clause_list updating_clause_list_1  */
#line 597 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list));
        }
#line 3248 "generated/cypher_gram.c"
    break;

  case 28: /* query_part_last: reading_clause_list updating_clause_list_0 return  */
#line 601 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend(list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3256 "generated/cypher_gram.c"
    break;

  case 29: /* query_part_last: reading_clause_list call_stmt  */
#line 605 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node)));
        }
#line 3264 "generated/cypher_gram.c"
    break;

  case 30: /* reading_clause_list: %empty  */
#line 612 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 3272 "generated/cypher_gram.c"
    break;

  case 31: /* reading_clause_list: reading_clause_list reading_clause  */
#line 616 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3280 "generated/cypher_gram.c"
    break;

  case 35: /* updating_clause_list_0: %empty  */
#line 629 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 3288 "generated/cypher_gram.c"
    break;

  case 37: /* updating_clause_list_1: updating_clause  */
#line 637 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3296 "generated/cypher_gram.c"
    break;

  case 38: /* updating_clause_list_1: updating_clause_list_1 updating_clause  */
#line 641 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3304 "generated/cypher_gram.c"
    break;

  case 44: /* subquery_stmt: subquery_stmt_with_return  */
#line 656 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3312 "generated/cypher_gram.c"
    break;

  case 45: /* subquery_stmt: subquery_stmt_no_return  */
#line 660 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3320 "generated/cypher_gram.c"
    break;

  case 46: /* subquery_stmt_with_return: single_subquery  */
#line 667 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3328 "generated/cypher_gram.c"
    break;

  case 47: /* subquery_stmt_with_return: subquery_stmt_with_return UNION all_or_distinct subquery_stmt_with_return  */
#line 671 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1(make_set_op(SETOP_UNION, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.boolean), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list)));
        }
#line 3336 "generated/cypher_gram.c"
    break;

  case 48: /* subquery_stmt_no_return: single_subquery_no_return  */
#line 678 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3344 "generated/cypher_gram.c"
    break;

  case 49: /* subquery_stmt_no_return: subquery_stmt_no_return UNION all_or_distinct subquery_stmt_no_return  */
#line 682 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1(make_subquery_returnless_set_op(SETOP_UNION, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.boolean), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list)));
        }
#line 3352 "generated/cypher_gram.c"
    break;

  case 50: /* single_subquery: subquery_part_init reading_clause_list return  */
#line 689 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node)));
        }
#line 3360 "generated/cypher_gram.c"
    break;

  case 51: /* single_subquery_no_return: subquery_part_init reading_clause_list  */
#line 696 "grammar/cypher_gram.y"
                                           { ((*yyvalp).list) = list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list),(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list)); }
#line 3366 "generated/cypher_gram.c"
    break;

  case 52: /* single_subquery_no_return: subquery_pattern  */
#line 697 "grammar/cypher_gram.y"
                       { ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node)); }
#line 3372 "generated/cypher_gram.c"
    break;

  case 53: /* subquery_part_init: %empty  */
#line 702 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 3380 "generated/cypher_gram.c"
    break;

  case 54: /* subquery_part_init: subquery_part_init reading_clause_list with  */
#line 706 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend(list_concat((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));    
        }
#line 3388 "generated/cypher_gram.c"
    break;

  case 55: /* cypher_varlen_opt: '*' cypher_range_opt  */
#line 713 "grammar/cypher_gram.y"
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
#line 3411 "generated/cypher_gram.c"
    break;

  case 56: /* cypher_varlen_opt: %empty  */
#line 732 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 3419 "generated/cypher_gram.c"
    break;

  case 57: /* cypher_range_opt: cypher_range_idx  */
#line 739 "grammar/cypher_gram.y"
        {
            A_Indices  *n;

            n = makeNode(A_Indices);
            n->lidx = copyObject((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
            n->uidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            ((*yyvalp).node) = (Node *) n;
        }
#line 3432 "generated/cypher_gram.c"
    break;

  case 58: /* cypher_range_opt: cypher_range_idx_opt DOT_DOT cypher_range_idx_opt  */
#line 748 "grammar/cypher_gram.y"
        {
            A_Indices  *n;

            n = makeNode(A_Indices);
            n->lidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->uidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            ((*yyvalp).node) = (Node *) n;
        }
#line 3445 "generated/cypher_gram.c"
    break;

  case 59: /* cypher_range_opt: %empty  */
#line 757 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *) makeNode(A_Indices);
        }
#line 3453 "generated/cypher_gram.c"
    break;

  case 60: /* cypher_range_idx: Iconst  */
#line 764 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_int_const((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.integer), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 3461 "generated/cypher_gram.c"
    break;

  case 62: /* cypher_range_idx_opt: %empty  */
#line 771 "grammar/cypher_gram.y"
                                                        { ((*yyvalp).node) = NULL; }
#line 3467 "generated/cypher_gram.c"
    break;

  case 64: /* return: RETURN DISTINCT return_item_list order_by_opt skip_opt limit_opt  */
#line 782 "grammar/cypher_gram.y"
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
#line 3484 "generated/cypher_gram.c"
    break;

  case 65: /* return: RETURN return_item_list order_by_opt skip_opt limit_opt  */
#line 795 "grammar/cypher_gram.y"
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
#line 3501 "generated/cypher_gram.c"
    break;

  case 66: /* return_item_list: return_item  */
#line 812 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3509 "generated/cypher_gram.c"
    break;

  case 67: /* return_item_list: return_item_list ',' return_item  */
#line 816 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3517 "generated/cypher_gram.c"
    break;

  case 68: /* return_item: expr AS var_name_alias  */
#line 823 "grammar/cypher_gram.y"
        {
            ResTarget *n;

            n = makeNode(ResTarget);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            n->indirection = NIL;
            n->val = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3533 "generated/cypher_gram.c"
    break;

  case 69: /* return_item: expr  */
#line 835 "grammar/cypher_gram.y"
        {
            ResTarget *n;

            n = makeNode(ResTarget);
            n->name = NULL;
            n->indirection = NIL;
            n->val = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3549 "generated/cypher_gram.c"
    break;

  case 70: /* return_item: '*'  */
#line 847 "grammar/cypher_gram.y"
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
#line 3570 "generated/cypher_gram.c"
    break;

  case 71: /* order_by_opt: %empty  */
#line 867 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 3578 "generated/cypher_gram.c"
    break;

  case 72: /* order_by_opt: ORDER BY sort_item_list  */
#line 871 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 3586 "generated/cypher_gram.c"
    break;

  case 73: /* sort_item_list: sort_item  */
#line 878 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3594 "generated/cypher_gram.c"
    break;

  case 74: /* sort_item_list: sort_item_list ',' sort_item  */
#line 882 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3602 "generated/cypher_gram.c"
    break;

  case 75: /* sort_item: expr order_opt  */
#line 889 "grammar/cypher_gram.y"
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
#line 3619 "generated/cypher_gram.c"
    break;

  case 76: /* order_opt: %empty  */
#line 905 "grammar/cypher_gram.y"
        {
            ((*yyvalp).integer) = SORTBY_DEFAULT; /* is the same with SORTBY_ASC */
        }
#line 3627 "generated/cypher_gram.c"
    break;

  case 77: /* order_opt: ASC  */
#line 909 "grammar/cypher_gram.y"
        {
            ((*yyvalp).integer) = SORTBY_ASC;
        }
#line 3635 "generated/cypher_gram.c"
    break;

  case 78: /* order_opt: ASCENDING  */
#line 913 "grammar/cypher_gram.y"
        {
            ((*yyvalp).integer) = SORTBY_ASC;
        }
#line 3643 "generated/cypher_gram.c"
    break;

  case 79: /* order_opt: DESC  */
#line 917 "grammar/cypher_gram.y"
        {
            ((*yyvalp).integer) = SORTBY_DESC;
        }
#line 3651 "generated/cypher_gram.c"
    break;

  case 80: /* order_opt: DESCENDING  */
#line 921 "grammar/cypher_gram.y"
        {
            ((*yyvalp).integer) = SORTBY_DESC;
        }
#line 3659 "generated/cypher_gram.c"
    break;

  case 81: /* skip_opt: %empty  */
#line 928 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 3667 "generated/cypher_gram.c"
    break;

  case 82: /* skip_opt: SKIP expr  */
#line 932 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
        }
#line 3675 "generated/cypher_gram.c"
    break;

  case 83: /* limit_opt: %empty  */
#line 939 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 3683 "generated/cypher_gram.c"
    break;

  case 84: /* limit_opt: LIMIT expr  */
#line 943 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
        }
#line 3691 "generated/cypher_gram.c"
    break;

  case 85: /* with: WITH DISTINCT return_item_list order_by_opt skip_opt limit_opt where_opt  */
#line 950 "grammar/cypher_gram.y"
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
#line 3712 "generated/cypher_gram.c"
    break;

  case 86: /* with: WITH return_item_list order_by_opt skip_opt limit_opt where_opt  */
#line 967 "grammar/cypher_gram.y"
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
#line 3733 "generated/cypher_gram.c"
    break;

  case 87: /* match: optional_opt MATCH pattern where_opt  */
#line 991 "grammar/cypher_gram.y"
        {
            cypher_match *n;

            n = make_ag_node(cypher_match);
            n->optional = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.boolean);
            n->pattern = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            n->where = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3748 "generated/cypher_gram.c"
    break;

  case 88: /* optional_opt: OPTIONAL  */
#line 1005 "grammar/cypher_gram.y"
        {
            ((*yyvalp).boolean) = true;
        }
#line 3756 "generated/cypher_gram.c"
    break;

  case 89: /* optional_opt: %empty  */
#line 1009 "grammar/cypher_gram.y"
        {
            ((*yyvalp).boolean) = false;
        }
#line 3764 "generated/cypher_gram.c"
    break;

  case 90: /* unwind: UNWIND expr AS var_name_alias  */
#line 1017 "grammar/cypher_gram.y"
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
#line 3782 "generated/cypher_gram.c"
    break;

  case 91: /* create: CREATE pattern  */
#line 1037 "grammar/cypher_gram.y"
        {
            cypher_create *n;

            n = make_ag_node(cypher_create);
            n->pattern = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3795 "generated/cypher_gram.c"
    break;

  case 92: /* set: SET set_item_list  */
#line 1053 "grammar/cypher_gram.y"
        {
            cypher_set *n;

            n = make_ag_node(cypher_set);
            n->items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            n->is_remove = false;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3810 "generated/cypher_gram.c"
    break;

  case 93: /* set_item_list: set_item  */
#line 1067 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3818 "generated/cypher_gram.c"
    break;

  case 94: /* set_item_list: set_item_list ',' set_item  */
#line 1071 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3826 "generated/cypher_gram.c"
    break;

  case 95: /* set_item: expr '=' expr  */
#line 1078 "grammar/cypher_gram.y"
        {
            cypher_set_item *n;

            n = make_ag_node(cypher_set_item);
            n->prop = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->expr = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->is_add = false;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3842 "generated/cypher_gram.c"
    break;

  case 96: /* set_item: expr PLUS_EQ expr  */
#line 1090 "grammar/cypher_gram.y"
        {
            cypher_set_item *n;

            n = make_ag_node(cypher_set_item);
            n->prop = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->expr = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->is_add = true;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3858 "generated/cypher_gram.c"
    break;

  case 97: /* remove: REMOVE remove_item_list  */
#line 1105 "grammar/cypher_gram.y"
        {
            cypher_set *n;

            n = make_ag_node(cypher_set);
            n->items = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            n->is_remove = true;
             n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3873 "generated/cypher_gram.c"
    break;

  case 98: /* remove_item_list: remove_item  */
#line 1119 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3881 "generated/cypher_gram.c"
    break;

  case 99: /* remove_item_list: remove_item_list ',' remove_item  */
#line 1123 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 3889 "generated/cypher_gram.c"
    break;

  case 100: /* remove_item: expr  */
#line 1130 "grammar/cypher_gram.y"
        {
            cypher_set_item *n;

            n = make_ag_node(cypher_set_item);
            n->prop = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->expr = make_null_const(-1);
            n->is_add = false;

            ((*yyvalp).node) = (Node *)n;
        }
#line 3904 "generated/cypher_gram.c"
    break;

  case 101: /* delete: detach_opt DELETE expr_list  */
#line 1148 "grammar/cypher_gram.y"
        {
            cypher_delete *n;

            n = make_ag_node(cypher_delete);
            n->detach = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.boolean);
            n->exprs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 3919 "generated/cypher_gram.c"
    break;

  case 102: /* detach_opt: DETACH  */
#line 1162 "grammar/cypher_gram.y"
        {
            ((*yyvalp).boolean) = true;
        }
#line 3927 "generated/cypher_gram.c"
    break;

  case 103: /* detach_opt: %empty  */
#line 1166 "grammar/cypher_gram.y"
        {
            ((*yyvalp).boolean) = false;
        }
#line 3935 "generated/cypher_gram.c"
    break;

  case 104: /* merge: MERGE path merge_actions_opt  */
#line 1176 "grammar/cypher_gram.y"
        {
            cypher_merge *n;

            n = make_ag_node(cypher_merge);
            n->path = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->on_match = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions).on_match;
            n->on_create = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions).on_create;

            ((*yyvalp).node) = (Node *)n;
        }
#line 3950 "generated/cypher_gram.c"
    break;

  case 105: /* merge_actions_opt: %empty  */
#line 1190 "grammar/cypher_gram.y"
        {
            ((*yyvalp).merge_actions).on_match = NIL;
            ((*yyvalp).merge_actions).on_create = NIL;
        }
#line 3959 "generated/cypher_gram.c"
    break;

  case 106: /* merge_actions_opt: merge_actions  */
#line 1195 "grammar/cypher_gram.y"
        {
            ((*yyvalp).merge_actions) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions);
        }
#line 3967 "generated/cypher_gram.c"
    break;

  case 107: /* merge_actions: merge_action  */
#line 1202 "grammar/cypher_gram.y"
        {
            ((*yyvalp).merge_actions) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.merge_actions);
        }
#line 3975 "generated/cypher_gram.c"
    break;

  case 108: /* merge_actions: merge_actions merge_action  */
#line 1206 "grammar/cypher_gram.y"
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
#line 4000 "generated/cypher_gram.c"
    break;

  case 109: /* merge_action: ON MATCH SET set_item_list  */
#line 1230 "grammar/cypher_gram.y"
        {
            ((*yyvalp).merge_actions).on_match = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            ((*yyvalp).merge_actions).on_create = NIL;
        }
#line 4009 "generated/cypher_gram.c"
    break;

  case 110: /* merge_action: ON CREATE SET set_item_list  */
#line 1235 "grammar/cypher_gram.y"
        {
            ((*yyvalp).merge_actions).on_match = NIL;
            ((*yyvalp).merge_actions).on_create = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
        }
#line 4018 "generated/cypher_gram.c"
    break;

  case 111: /* where_opt: %empty  */
#line 1247 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 4026 "generated/cypher_gram.c"
    break;

  case 112: /* where_opt: WHERE expr  */
#line 1251 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
        }
#line 4034 "generated/cypher_gram.c"
    break;

  case 113: /* utility_option_list: utility_option_elem  */
#line 1258 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4042 "generated/cypher_gram.c"
    break;

  case 114: /* utility_option_list: utility_option_list ',' utility_option_elem  */
#line 1262 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4050 "generated/cypher_gram.c"
    break;

  case 115: /* utility_option_elem: utility_option_name utility_option_arg  */
#line 1269 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeDefElem((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.string), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4058 "generated/cypher_gram.c"
    break;

  case 116: /* utility_option_name: IDENTIFIER  */
#line 1276 "grammar/cypher_gram.y"
        {
            char *modified_name = downcase_truncate_identifier((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string), strlen((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)),
                                                               true);
            ((*yyvalp).string) = modified_name;
        }
#line 4068 "generated/cypher_gram.c"
    break;

  case 117: /* utility_option_name: safe_keywords  */
#line 1282 "grammar/cypher_gram.y"
        {
            char *name = pstrdup((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword));
            char *modified_name = downcase_truncate_identifier(name,
                                                               strlen(name),
                                                               true);
            ((*yyvalp).string) = modified_name;
        }
#line 4080 "generated/cypher_gram.c"
    break;

  case 118: /* utility_option_arg: IDENTIFIER  */
#line 1293 "grammar/cypher_gram.y"
        {
            char *modified_val = downcase_truncate_identifier((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string), strlen((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)),
                                                              true);
            ((*yyvalp).node) = (Node *)makeString(modified_val);
        }
#line 4090 "generated/cypher_gram.c"
    break;

  case 119: /* utility_option_arg: INTEGER  */
#line 1299 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeInteger((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.integer));
        }
#line 4098 "generated/cypher_gram.c"
    break;

  case 120: /* utility_option_arg: TRUE_P  */
#line 1303 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeString("true");
        }
#line 4106 "generated/cypher_gram.c"
    break;

  case 121: /* utility_option_arg: FALSE_P  */
#line 1307 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeString("false");
        }
#line 4114 "generated/cypher_gram.c"
    break;

  case 122: /* utility_option_arg: %empty  */
#line 1311 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 4122 "generated/cypher_gram.c"
    break;

  case 123: /* pattern: path  */
#line 1323 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4130 "generated/cypher_gram.c"
    break;

  case 124: /* pattern: pattern ',' path  */
#line 1327 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4138 "generated/cypher_gram.c"
    break;

  case 126: /* pgadj_path: IDENTIFIER '(' simple_path ')'  */
#line 1336 "grammar/cypher_gram.y"
        {
            cypher_path *n = make_ag_node(cypher_path);
            if (pg_strcasecmp((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.string),"shortestPath")==0)
                n->selector = "shortestpath";
            else if (pg_strcasecmp((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.string),"allShortestPaths")==0)
                n->selector = "allshortestpaths";
            else
                ereport(ERROR,(errcode(ERRCODE_SYNTAX_ERROR),
                        errmsg("unknown path selector"),ag_scanner_errposition((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc),scanner)));
            n->path = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);
            ((*yyvalp).node) = (Node *)n;
        }
#line 4156 "generated/cypher_gram.c"
    break;

  case 128: /* path: var_name '=' pgadj_path  */
#line 1354 "grammar/cypher_gram.y"
        {
            cypher_path *p;

            p = (cypher_path *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            p->var_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string);
            p->parsed_var_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string);
            p->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)p;
        }
#line 4171 "generated/cypher_gram.c"
    break;

  case 129: /* anonymous_path: simple_path_opt_parens  */
#line 1369 "grammar/cypher_gram.y"
        {
            cypher_path *n;

            n = make_ag_node(cypher_path);
            n->path = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            n->var_name = NULL;
            n->parsed_var_name = NULL;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4187 "generated/cypher_gram.c"
    break;

  case 131: /* simple_path_opt_parens: '(' simple_path ')'  */
#line 1385 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
        }
#line 4195 "generated/cypher_gram.c"
    break;

  case 132: /* simple_path: path_node  */
#line 1393 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4203 "generated/cypher_gram.c"
    break;

  case 133: /* simple_path: simple_path path_relationship path_node  */
#line 1397 "grammar/cypher_gram.y"
        {
            /* pgadj: retain raw A_Indices, no AGE VLE lowering. */
            ((*yyvalp).list) = lappend(lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4212 "generated/cypher_gram.c"
    break;

  case 134: /* path_node: '(' var_name_opt label_opt properties_opt ')'  */
#line 1405 "grammar/cypher_gram.y"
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
#line 4231 "generated/cypher_gram.c"
    break;

  case 135: /* path_node: '(' var_name_opt ':' label_name ':' label_name properties_opt ')'  */
#line 1420 "grammar/cypher_gram.y"
        {
            cypher_node *n = make_ag_node(cypher_node);
            n->name = n->parsed_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-6)].yystate.yysemantics.yyval.string);
            n->label = n->parsed_label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.string);
            n->second_label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string);
            n->props = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-6)].yystate.yyloc);
            ((*yyvalp).node) = (Node *)n;
        }
#line 4245 "generated/cypher_gram.c"
    break;

  case 136: /* path_node: '(' var_name_opt label_opt '=' properties_opt ')'  */
#line 1430 "grammar/cypher_gram.y"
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
#line 4264 "generated/cypher_gram.c"
    break;

  case 137: /* path_relationship: '-' path_relationship_body '-'  */
#line 1448 "grammar/cypher_gram.y"
        {
            cypher_relationship *n = (cypher_relationship *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            n->dir = CYPHER_REL_DIR_NONE;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
        }
#line 4277 "generated/cypher_gram.c"
    break;

  case 138: /* path_relationship: '-' path_relationship_body '-' '>'  */
#line 1457 "grammar/cypher_gram.y"
        {
            cypher_relationship *n = (cypher_relationship *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);

            n->dir = CYPHER_REL_DIR_RIGHT;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
        }
#line 4290 "generated/cypher_gram.c"
    break;

  case 139: /* path_relationship: '<' '-' path_relationship_body '-'  */
#line 1466 "grammar/cypher_gram.y"
        {
            cypher_relationship *n = (cypher_relationship *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            n->dir = CYPHER_REL_DIR_LEFT;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
        }
#line 4303 "generated/cypher_gram.c"
    break;

  case 140: /* rel_types_opt: %empty  */
#line 1478 "grammar/cypher_gram.y"
                { ((*yyvalp).list) = NIL; }
#line 4309 "generated/cypher_gram.c"
    break;

  case 141: /* rel_types_opt: ':' rel_types  */
#line 1479 "grammar/cypher_gram.y"
                    { ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list); }
#line 4315 "generated/cypher_gram.c"
    break;

  case 142: /* rel_types: label_name  */
#line 1482 "grammar/cypher_gram.y"
               { ((*yyvalp).list) = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string))); }
#line 4321 "generated/cypher_gram.c"
    break;

  case 143: /* rel_types: rel_types '|' label_name  */
#line 1483 "grammar/cypher_gram.y"
                               { ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list),makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string))); }
#line 4327 "generated/cypher_gram.c"
    break;

  case 144: /* rel_types: rel_types '|' ':' label_name  */
#line 1484 "grammar/cypher_gram.y"
                                   { ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list),makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string))); }
#line 4333 "generated/cypher_gram.c"
    break;

  case 145: /* path_relationship_body: '[' var_name_opt rel_types_opt cypher_varlen_opt properties_opt ']'  */
#line 1489 "grammar/cypher_gram.y"
        {
            cypher_relationship *n;

            n = make_ag_node(cypher_relationship);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.string);
            n->parsed_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.string);
            n->types = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list);
            n->label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list) ? strVal(linitial((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list))) : NULL;
            n->parsed_label = n->label;
            n->varlen = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->use_equals = false;
            n->props = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4353 "generated/cypher_gram.c"
    break;

  case 146: /* path_relationship_body: '[' var_name_opt rel_types_opt cypher_varlen_opt '=' properties_opt ']'  */
#line 1505 "grammar/cypher_gram.y"
        {
            cypher_relationship *n;

            n = make_ag_node(cypher_relationship);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.string);
            n->parsed_name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.string);
            n->types = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list);
            n->label = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list) ? strVal(linitial((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list))) : NULL;
            n->parsed_label = n->label;
            n->varlen = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->use_equals = true;
            n->props = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4373 "generated/cypher_gram.c"
    break;

  case 147: /* path_relationship_body: %empty  */
#line 1522 "grammar/cypher_gram.y"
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
#line 4392 "generated/cypher_gram.c"
    break;

  case 148: /* label_opt: %empty  */
#line 1540 "grammar/cypher_gram.y"
        {
            ((*yyvalp).string) = NULL;
        }
#line 4400 "generated/cypher_gram.c"
    break;

  case 149: /* label_opt: ':' label_name  */
#line 1544 "grammar/cypher_gram.y"
        {
            ((*yyvalp).string) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
        }
#line 4408 "generated/cypher_gram.c"
    break;

  case 150: /* properties_opt: %empty  */
#line 1551 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 4416 "generated/cypher_gram.c"
    break;

  case 152: /* properties_opt: PARAMETER  */
#line 1556 "grammar/cypher_gram.y"
        {
            cypher_param *n;

            n = make_ag_node(cypher_param);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4430 "generated/cypher_gram.c"
    break;

  case 153: /* expr: expr OR expr  */
#line 1574 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_or_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4438 "generated/cypher_gram.c"
    break;

  case 154: /* expr: expr AND expr  */
#line 1578 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_and_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4446 "generated/cypher_gram.c"
    break;

  case 155: /* expr: expr XOR expr  */
#line 1582 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_xor_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4454 "generated/cypher_gram.c"
    break;

  case 156: /* expr: NOT expr  */
#line 1586 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_not_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4462 "generated/cypher_gram.c"
    break;

  case 157: /* expr: expr '=' expr  */
#line 1590 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), "=", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4470 "generated/cypher_gram.c"
    break;

  case 158: /* expr: expr NOT_EQ expr  */
#line 1594 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), "<>", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4478 "generated/cypher_gram.c"
    break;

  case 159: /* expr: expr '<' expr  */
#line 1598 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), "<", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4486 "generated/cypher_gram.c"
    break;

  case 160: /* expr: expr LT_EQ expr  */
#line 1602 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), "<=", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4494 "generated/cypher_gram.c"
    break;

  case 161: /* expr: expr '>' expr  */
#line 1606 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), ">", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4502 "generated/cypher_gram.c"
    break;

  case 162: /* expr: expr GT_EQ expr  */
#line 1610 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_comparison_expression((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), ">=", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4510 "generated/cypher_gram.c"
    break;

  case 163: /* expr: expr qual_op expr  */
#line 1614 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *) makeA_Expr(AEXPR_OP, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4518 "generated/cypher_gram.c"
    break;

  case 164: /* expr: qual_op expr  */
#line 1618 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *) makeA_Expr(AEXPR_OP, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4526 "generated/cypher_gram.c"
    break;

  case 165: /* expr: expr '+' expr  */
#line 1622 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "+", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4534 "generated/cypher_gram.c"
    break;

  case 166: /* expr: expr '-' expr  */
#line 1626 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "-", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4542 "generated/cypher_gram.c"
    break;

  case 167: /* expr: expr '*' expr  */
#line 1630 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "*", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4550 "generated/cypher_gram.c"
    break;

  case 168: /* expr: expr '/' expr  */
#line 1634 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "/", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4558 "generated/cypher_gram.c"
    break;

  case 169: /* expr: expr '%' expr  */
#line 1638 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "%", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4566 "generated/cypher_gram.c"
    break;

  case 170: /* expr: expr '^' expr  */
#line 1642 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "^", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4574 "generated/cypher_gram.c"
    break;

  case 171: /* expr: expr IN expr  */
#line 1646 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_IN, "=", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4582 "generated/cypher_gram.c"
    break;

  case 172: /* expr: expr IS NULL_P  */
#line 1650 "grammar/cypher_gram.y"
        {
            NullTest *n;

            n = makeNode(NullTest);
            n->arg = (Expr *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->nulltesttype = IS_NULL;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4597 "generated/cypher_gram.c"
    break;

  case 173: /* expr: expr IS NOT NULL_P  */
#line 1661 "grammar/cypher_gram.y"
        {
            NullTest *n;

            n = makeNode(NullTest);
            n->arg = (Expr *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->nulltesttype = IS_NOT_NULL;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4612 "generated/cypher_gram.c"
    break;

  case 174: /* expr: '-' expr  */
#line 1672 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = do_negate((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4620 "generated/cypher_gram.c"
    break;

  case 175: /* expr: expr STARTS WITH expr  */
#line 1676 "grammar/cypher_gram.y"
        {
            cypher_string_match *n;

            n = make_ag_node(cypher_string_match);
            n->operation = CSMO_STARTS_WITH;
            n->lhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->rhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4636 "generated/cypher_gram.c"
    break;

  case 176: /* expr: expr ENDS WITH expr  */
#line 1688 "grammar/cypher_gram.y"
        {
            cypher_string_match *n;

            n = make_ag_node(cypher_string_match);
            n->operation = CSMO_ENDS_WITH;
            n->lhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->rhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4652 "generated/cypher_gram.c"
    break;

  case 177: /* expr: expr CONTAINS expr  */
#line 1700 "grammar/cypher_gram.y"
        {
            cypher_string_match *n;

            n = make_ag_node(cypher_string_match);
            n->operation = CSMO_CONTAINS;
            n->lhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->rhs = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 4668 "generated/cypher_gram.c"
    break;

  case 178: /* expr: expr '[' expr ']'  */
#line 1712 "grammar/cypher_gram.y"
        {
            A_Indices *i;

            i = makeNode(A_Indices);
            i->is_slice = false;
            i->lidx = NULL;
            i->uidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = append_indirection((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (Node *)i);
        }
#line 4683 "generated/cypher_gram.c"
    break;

  case 179: /* expr: expr '[' expr_opt DOT_DOT expr_opt ']'  */
#line 1723 "grammar/cypher_gram.y"
        {
            A_Indices *i;

            i = makeNode(A_Indices);
            i->is_slice = true;
            i->lidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            i->uidx = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = append_indirection((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (Node *)i);
        }
#line 4698 "generated/cypher_gram.c"
    break;

  case 180: /* expr: expr '.' expr  */
#line 1741 "grammar/cypher_gram.y"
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
#line 4807 "generated/cypher_gram.c"
    break;

  case 181: /* expr: expr '-' '>' expr  */
#line 1846 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (Node *)makeSimpleA_Expr(AEXPR_OP, "->", (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
        }
#line 4815 "generated/cypher_gram.c"
    break;

  case 182: /* expr: expr TYPECAST generic_type  */
#line 1850 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_typecast_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
        }
#line 4823 "generated/cypher_gram.c"
    break;

  case 184: /* expr_opt: %empty  */
#line 1858 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 4831 "generated/cypher_gram.c"
    break;

  case 186: /* expr_list: expr  */
#line 1866 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4839 "generated/cypher_gram.c"
    break;

  case 187: /* expr_list: expr_list ',' expr  */
#line 1870 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 4847 "generated/cypher_gram.c"
    break;

  case 188: /* expr_list_opt: %empty  */
#line 1877 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 4855 "generated/cypher_gram.c"
    break;

  case 192: /* expr_func_norm: func_name '(' ')'  */
#line 1890 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_function_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), NIL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
        }
#line 4863 "generated/cypher_gram.c"
    break;

  case 193: /* expr_func_norm: func_name '(' expr_list ')'  */
#line 1894 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_function_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
        }
#line 4871 "generated/cypher_gram.c"
    break;

  case 194: /* expr_func_norm: func_name '(' '*' ')'  */
#line 1899 "grammar/cypher_gram.y"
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
#line 4890 "generated/cypher_gram.c"
    break;

  case 195: /* expr_func_norm: func_name '(' DISTINCT expr_list ')'  */
#line 1914 "grammar/cypher_gram.y"
        {
            FuncCall *n = (FuncCall *)make_distinct_function_expr((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yyloc));
            ((*yyvalp).node) = (Node *)n;
        }
#line 4899 "generated/cypher_gram.c"
    break;

  case 196: /* expr_func_subexpr: COALESCE '(' expr_list ')'  */
#line 1922 "grammar/cypher_gram.y"
        {
            CoalesceExpr *c;

            c = makeNode(CoalesceExpr);
            c->args = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            c->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);
            ((*yyvalp).node) = (Node *) c;
        }
#line 4912 "generated/cypher_gram.c"
    break;

  case 197: /* expr_func_subexpr: EXISTS '(' anonymous_path ')'  */
#line 1931 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_exists_pattern_sublink((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc));
        }
#line 4920 "generated/cypher_gram.c"
    break;

  case 198: /* expr_func_subexpr: EXISTS '(' property_value ')'  */
#line 1935 "grammar/cypher_gram.y"
        {
            FuncCall *n;
            n = makeFuncCall(list_make1(makeString("exists")),
                                    list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node)), COERCE_SQL_SYNTAX, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));

            ((*yyvalp).node) = (Node *)n;

        }
#line 4933 "generated/cypher_gram.c"
    break;

  case 199: /* expr_func_subexpr: COUNT '(' ')'  */
#line 1944 "grammar/cypher_gram.y"
                {
            ((*yyvalp).node) = make_function_expr(list_make1(makeString("count")), NIL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
		}
#line 4941 "generated/cypher_gram.c"
    break;

  case 200: /* expr_func_subexpr: COUNT '(' expr_list ')'  */
#line 1948 "grammar/cypher_gram.y"
                {
            ((*yyvalp).node) = make_function_expr(list_make1(makeString("count")), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc));
		}
#line 4949 "generated/cypher_gram.c"
    break;

  case 201: /* expr_func_subexpr: COUNT '(' DISTINCT expr_list ')'  */
#line 1952 "grammar/cypher_gram.y"
                {
            FuncCall *n = (FuncCall *)make_distinct_function_expr(
									  list_make1(makeString("count")), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yyloc));
            ((*yyvalp).node) = (Node *)n;
        }
#line 4959 "generated/cypher_gram.c"
    break;

  case 202: /* expr_func_subexpr: COUNT '(' '*' ')'  */
#line 1958 "grammar/cypher_gram.y"
                {
            FuncCall *n = (FuncCall *)make_star_function_expr(
									  list_make1(makeString("count")), NIL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc));
            ((*yyvalp).node) = (Node *)n;
		}
#line 4969 "generated/cypher_gram.c"
    break;

  case 203: /* expr_func_subexpr: ALL '(' expr IN expr WHERE expr ')'  */
#line 1964 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_predicate_function_node(CPFK_ALL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yyloc));
        }
#line 4977 "generated/cypher_gram.c"
    break;

  case 204: /* expr_func_subexpr: ANY_P '(' expr IN expr WHERE expr ')'  */
#line 1968 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_predicate_function_node(CPFK_ANY, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yyloc));
        }
#line 4985 "generated/cypher_gram.c"
    break;

  case 205: /* expr_func_subexpr: NONE '(' expr IN expr WHERE expr ')'  */
#line 1972 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_predicate_function_node(CPFK_NONE, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yyloc));
        }
#line 4993 "generated/cypher_gram.c"
    break;

  case 206: /* expr_func_subexpr: SINGLE '(' expr IN expr WHERE expr ')'  */
#line 1976 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_predicate_function_node(CPFK_SINGLE, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yyloc));
        }
#line 5001 "generated/cypher_gram.c"
    break;

  case 207: /* expr_func_subexpr: REDUCE '(' var_name '=' expr ',' var_name IN expr '|' expr ')'  */
#line 1980 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_reduce_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-9)].yystate.yysemantics.yyval.string), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.string), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-11)].yystate.yyloc));
        }
#line 5009 "generated/cypher_gram.c"
    break;

  case 208: /* expr_subquery: EXISTS '{' subquery_stmt '}'  */
#line 1987 "grammar/cypher_gram.y"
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
            ((*yyvalp).node) = (Node *)n;
        }
#line 5032 "generated/cypher_gram.c"
    break;

  case 209: /* expr_subquery: COUNT '{' subquery_stmt '}'  */
#line 2006 "grammar/cypher_gram.y"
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
#line 5069 "generated/cypher_gram.c"
    break;

  case 210: /* subquery_pattern: anonymous_path where_opt  */
#line 2042 "grammar/cypher_gram.y"
        {
            cypher_match *n;

            n = make_ag_node(cypher_match);
            n->pattern = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node));
            n->where = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5083 "generated/cypher_gram.c"
    break;

  case 211: /* property_value: expr_var '.' property_key_name  */
#line 2055 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = append_indirection((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node), (Node *)makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
        }
#line 5091 "generated/cypher_gram.c"
    break;

  case 213: /* expr_atom: PARAMETER  */
#line 2063 "grammar/cypher_gram.y"
        {
            cypher_param *n;

            n = make_ag_node(cypher_param);
            n->name = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5105 "generated/cypher_gram.c"
    break;

  case 214: /* expr_atom: '(' expr ')'  */
#line 2073 "grammar/cypher_gram.y"
        {
            Node *n = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);

            if (is_ag_node(n, cypher_comparison_aexpr) ||
                is_ag_node(n, cypher_comparison_boolexpr))
            {
                n = (Node *)makeBoolExpr(AND_EXPR, list_make1(n), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc));
            }
            ((*yyvalp).node) = n;
        }
#line 5120 "generated/cypher_gram.c"
    break;

  case 215: /* expr_atom: anonymous_path  */
#line 2084 "grammar/cypher_gram.y"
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
#line 5135 "generated/cypher_gram.c"
    break;

  case 220: /* expr_literal: INTEGER  */
#line 2102 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_int_const((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.integer), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5143 "generated/cypher_gram.c"
    break;

  case 221: /* expr_literal: DECIMAL  */
#line 2106 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_float_const((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5151 "generated/cypher_gram.c"
    break;

  case 222: /* expr_literal: STRING  */
#line 2110 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_string_const((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5159 "generated/cypher_gram.c"
    break;

  case 223: /* expr_literal: TRUE_P  */
#line 2114 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_bool_const(true, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5167 "generated/cypher_gram.c"
    break;

  case 224: /* expr_literal: FALSE_P  */
#line 2118 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_bool_const(false, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5175 "generated/cypher_gram.c"
    break;

  case 225: /* expr_literal: NULL_P  */
#line 2122 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = make_null_const((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc));
        }
#line 5183 "generated/cypher_gram.c"
    break;

  case 230: /* map: '{' map_keyval_list_opt '}'  */
#line 2133 "grammar/cypher_gram.y"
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
#line 5206 "generated/cypher_gram.c"
    break;

  case 231: /* map_keyval_list_opt: %empty  */
#line 2155 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 5214 "generated/cypher_gram.c"
    break;

  case 233: /* map_keyval_list: property_key_name ':' expr  */
#line 2163 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make2(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5222 "generated/cypher_gram.c"
    break;

  case 234: /* map_keyval_list: map_keyval_list ',' property_key_name ':' expr  */
#line 2167 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend(lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.list), makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string))), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5230 "generated/cypher_gram.c"
    break;

  case 235: /* map_projection: expr_var '{' map_projection_elem_list '}'  */
#line 2174 "grammar/cypher_gram.y"
        {
            cypher_map_projection *n;

            n = make_ag_node(cypher_map_projection);
            n->map_var = (ColumnRef *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->map_elements = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5245 "generated/cypher_gram.c"
    break;

  case 236: /* map_projection_elem_list: map_projection_elem  */
#line 2188 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5253 "generated/cypher_gram.c"
    break;

  case 237: /* map_projection_elem_list: map_projection_elem_list ',' map_projection_elem  */
#line 2192 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5261 "generated/cypher_gram.c"
    break;

  case 238: /* map_projection_elem: '.' property_key_name  */
#line 2199 "grammar/cypher_gram.y"
        {
            cypher_map_projection_element *n;

            n = make_ag_node(cypher_map_projection_element);
            n->type = PROPERTY_SELECTOR;
            n->key = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string);
            n->value = NULL;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5277 "generated/cypher_gram.c"
    break;

  case 239: /* map_projection_elem: expr_var  */
#line 2211 "grammar/cypher_gram.y"
        {
            cypher_map_projection_element *n;

            n = make_ag_node(cypher_map_projection_element);
            n->type = VARIABLE_SELECTOR;
            n->key = NULL;
            n->value = (Node *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5293 "generated/cypher_gram.c"
    break;

  case 240: /* map_projection_elem: property_key_name ':' expr  */
#line 2223 "grammar/cypher_gram.y"
        {
            cypher_map_projection_element *n;

            n = make_ag_node(cypher_map_projection_element);
            n->type = LITERAL_ENTRY;
            n->key = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string);
            n->value = (Node *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5309 "generated/cypher_gram.c"
    break;

  case 241: /* map_projection_elem: '.' '*'  */
#line 2235 "grammar/cypher_gram.y"
        {
            cypher_map_projection_element *n;

            n = make_ag_node(cypher_map_projection_element);
            n->type = ALL_PROPERTIES_SELECTOR;
            n->key = NULL;
            n->value = NULL;
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5325 "generated/cypher_gram.c"
    break;

  case 242: /* list: '[' expr_list_opt ']'  */
#line 2250 "grammar/cypher_gram.y"
        {
            cypher_list *n;

            n = make_ag_node(cypher_list);
            n->elems = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5338 "generated/cypher_gram.c"
    break;

  case 243: /* list_comprehension: '[' anonymous_path where_opt '|' expr ']'  */
#line 2267 "grammar/cypher_gram.y"
        {
            /* pgadj: a pattern comprehension carries a path instead of an iterator. */
            cypher_list_comprehension *n = make_ag_node(cypher_list_comprehension);
            n->expr = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-4)].yystate.yysemantics.yyval.node);
            n->where = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node);
            n->mapping_expr = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            ((*yyvalp).node) = (Node *)n;
        }
#line 5351 "generated/cypher_gram.c"
    break;

  case 244: /* list_comprehension: '[' expr IN expr ']'  */
#line 2276 "grammar/cypher_gram.y"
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
#line 5368 "generated/cypher_gram.c"
    break;

  case 245: /* list_comprehension: '[' expr IN expr WHERE expr ']'  */
#line 2289 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_list_comprehension_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-6)].yystate.yyloc));
        }
#line 5376 "generated/cypher_gram.c"
    break;

  case 246: /* list_comprehension: '[' expr IN expr '|' expr ']'  */
#line 2293 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_list_comprehension_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), NULL, (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-6)].yystate.yyloc));
        }
#line 5384 "generated/cypher_gram.c"
    break;

  case 247: /* list_comprehension: '[' expr IN expr WHERE expr '|' expr ']'  */
#line 2297 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = build_list_comprehension_node((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-7)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-5)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-8)].yystate.yyloc));
        }
#line 5392 "generated/cypher_gram.c"
    break;

  case 248: /* expr_case: CASE expr expr_case_when_list expr_case_default END_P  */
#line 2304 "grammar/cypher_gram.y"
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
#line 5408 "generated/cypher_gram.c"
    break;

  case 249: /* expr_case: CASE expr_case_when_list expr_case_default END_P  */
#line 2316 "grammar/cypher_gram.y"
        {
            CaseExpr *n;

            n = makeNode(CaseExpr);
            n->casetype = InvalidOid;
            n->args = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.list);
            n->defresult = (Expr *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);
            ((*yyvalp).node) = (Node *) n;
        }
#line 5423 "generated/cypher_gram.c"
    break;

  case 250: /* expr_case_when_list: expr_case_when  */
#line 2330 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5431 "generated/cypher_gram.c"
    break;

  case 251: /* expr_case_when_list: expr_case_when_list expr_case_when  */
#line 2334 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = lappend((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node));
        }
#line 5439 "generated/cypher_gram.c"
    break;

  case 252: /* expr_case_when: WHEN expr THEN expr  */
#line 2341 "grammar/cypher_gram.y"
        {
            CaseWhen   *n;

            n = makeNode(CaseWhen);
            n->expr = (Expr *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.node);
            n->result = (Expr *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-3)].yystate.yyloc);
            ((*yyvalp).node) = (Node *) n;
        }
#line 5453 "generated/cypher_gram.c"
    break;

  case 253: /* expr_case_default: ELSE expr  */
#line 2354 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.node);
        }
#line 5461 "generated/cypher_gram.c"
    break;

  case 254: /* expr_case_default: %empty  */
#line 2358 "grammar/cypher_gram.y"
        {
            ((*yyvalp).node) = NULL;
        }
#line 5469 "generated/cypher_gram.c"
    break;

  case 255: /* expr_var: var_name  */
#line 2365 "grammar/cypher_gram.y"
        {
            ColumnRef *n;

            n = makeNode(ColumnRef);
            n->fields = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
            n->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc);

            ((*yyvalp).node) = (Node *)n;
        }
#line 5483 "generated/cypher_gram.c"
    break;

  case 256: /* func_name: symbolic_name  */
#line 2381 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
        }
#line 5491 "generated/cypher_gram.c"
    break;

  case 257: /* func_name: safe_keywords '.' symbolic_name  */
#line 2391 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = list_make2(makeString((char *)(YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.keyword)), makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
        }
#line 5499 "generated/cypher_gram.c"
    break;

  case 259: /* var_name: symbolic_name  */
#line 2402 "grammar/cypher_gram.y"
    {
        if (has_internal_default_prefix((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)))
        {
            ereport(ERROR,
                (errcode(ERRCODE_SYNTAX_ERROR),
                    errmsg("%s is only for internal use", AGE_DEFAULT_PREFIX),
                    ag_scanner_errposition((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yyloc), scanner)));
        }
    }
#line 5513 "generated/cypher_gram.c"
    break;

  case 261: /* var_name_alias: safe_keywords  */
#line 2440 "grammar/cypher_gram.y"
    {
        /* safe_keywords already returns a pnstrdup-allocated copy via
         * KEYWORD_STRDUP, so no further pstrdup is needed. Mirrors the
         * established pattern used by schema_name's reserved_keyword
         * branch. */
        ((*yyvalp).string) = (char *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword);
    }
#line 5525 "generated/cypher_gram.c"
    break;

  case 262: /* var_name_opt: %empty  */
#line 2451 "grammar/cypher_gram.y"
        {
            ((*yyvalp).string) = NULL;
        }
#line 5533 "generated/cypher_gram.c"
    break;

  case 268: /* schema_name: reserved_keyword  */
#line 2472 "grammar/cypher_gram.y"
        {
            /* we don't need to copy it, as it already has been */
            ((*yyvalp).string) = (char *) (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword);
        }
#line 5542 "generated/cypher_gram.c"
    break;

  case 271: /* generic_type: type_name opt_type_modifiers  */
#line 2488 "grammar/cypher_gram.y"
        {
            TypeName *typname;

            typname = makeTypeName((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.string));
            typname->typmods = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list);
            typname->location = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yyloc);

            ((*yyvalp).node) = (Node *) typname;
        }
#line 5556 "generated/cypher_gram.c"
    break;

  case 272: /* opt_type_modifiers: '(' expr_list ')'  */
#line 2501 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
        }
#line 5564 "generated/cypher_gram.c"
    break;

  case 273: /* opt_type_modifiers: %empty  */
#line 2505 "grammar/cypher_gram.y"
        {
            ((*yyvalp).list) = NIL;
        }
#line 5572 "generated/cypher_gram.c"
    break;

  case 274: /* any_operator: all_op  */
#line 2515 "grammar/cypher_gram.y"
            {
                ((*yyvalp).list) = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
            }
#line 5580 "generated/cypher_gram.c"
    break;

  case 275: /* any_operator: symbolic_name  */
#line 2519 "grammar/cypher_gram.y"
            {
                ((*yyvalp).list) = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
            }
#line 5588 "generated/cypher_gram.c"
    break;

  case 276: /* any_operator: schema_name '.' any_operator  */
#line 2523 "grammar/cypher_gram.y"
            {
                ((*yyvalp).list) = lcons(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-2)].yystate.yysemantics.yyval.string)), (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.list));
            }
#line 5596 "generated/cypher_gram.c"
    break;

  case 279: /* math_op: '+'  */
#line 2534 "grammar/cypher_gram.y"
                                                                                { ((*yyvalp).string) = "+"; }
#line 5602 "generated/cypher_gram.c"
    break;

  case 280: /* math_op: '-'  */
#line 2535 "grammar/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "-"; }
#line 5608 "generated/cypher_gram.c"
    break;

  case 281: /* math_op: '*'  */
#line 2536 "grammar/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "*"; }
#line 5614 "generated/cypher_gram.c"
    break;

  case 282: /* math_op: '/'  */
#line 2537 "grammar/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "/"; }
#line 5620 "generated/cypher_gram.c"
    break;

  case 283: /* math_op: '%'  */
#line 2538 "grammar/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "%"; }
#line 5626 "generated/cypher_gram.c"
    break;

  case 284: /* math_op: '^'  */
#line 2539 "grammar/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "^"; }
#line 5632 "generated/cypher_gram.c"
    break;

  case 285: /* math_op: '<'  */
#line 2540 "grammar/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "<"; }
#line 5638 "generated/cypher_gram.c"
    break;

  case 286: /* math_op: '>'  */
#line 2541 "grammar/cypher_gram.y"
                                                                        { ((*yyvalp).string) = ">"; }
#line 5644 "generated/cypher_gram.c"
    break;

  case 287: /* math_op: '='  */
#line 2542 "grammar/cypher_gram.y"
                                                                        { ((*yyvalp).string) = "="; }
#line 5650 "generated/cypher_gram.c"
    break;

  case 288: /* math_op: LT_EQ  */
#line 2543 "grammar/cypher_gram.y"
                                                                { ((*yyvalp).string) = "<="; }
#line 5656 "generated/cypher_gram.c"
    break;

  case 289: /* math_op: GT_EQ  */
#line 2544 "grammar/cypher_gram.y"
                                                            { ((*yyvalp).string) = ">="; }
#line 5662 "generated/cypher_gram.c"
    break;

  case 290: /* math_op: NOT_EQ  */
#line 2545 "grammar/cypher_gram.y"
                                                                { ((*yyvalp).string) = "<>"; }
#line 5668 "generated/cypher_gram.c"
    break;

  case 291: /* qual_op: OP  */
#line 2550 "grammar/cypher_gram.y"
            {
                ((*yyvalp).list) = list_make1(makeString((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.string)));
            }
#line 5676 "generated/cypher_gram.c"
    break;

  case 292: /* qual_op: OPERATOR '(' any_operator ')'  */
#line 2554 "grammar/cypher_gram.y"
            {
                ((*yyvalp).list) = (YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (-1)].yystate.yysemantics.yyval.list);
            }
#line 5684 "generated/cypher_gram.c"
    break;

  case 293: /* safe_keywords: ALL  */
#line 2565 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5690 "generated/cypher_gram.c"
    break;

  case 294: /* safe_keywords: ANALYZE  */
#line 2566 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5696 "generated/cypher_gram.c"
    break;

  case 295: /* safe_keywords: AND  */
#line 2567 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5702 "generated/cypher_gram.c"
    break;

  case 296: /* safe_keywords: ANY_P  */
#line 2568 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5708 "generated/cypher_gram.c"
    break;

  case 297: /* safe_keywords: AS  */
#line 2569 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5714 "generated/cypher_gram.c"
    break;

  case 298: /* safe_keywords: ASC  */
#line 2570 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5720 "generated/cypher_gram.c"
    break;

  case 299: /* safe_keywords: ASCENDING  */
#line 2571 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5726 "generated/cypher_gram.c"
    break;

  case 300: /* safe_keywords: BY  */
#line 2572 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5732 "generated/cypher_gram.c"
    break;

  case 301: /* safe_keywords: CALL  */
#line 2573 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5738 "generated/cypher_gram.c"
    break;

  case 302: /* safe_keywords: CASE  */
#line 2574 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5744 "generated/cypher_gram.c"
    break;

  case 303: /* safe_keywords: COALESCE  */
#line 2575 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5750 "generated/cypher_gram.c"
    break;

  case 304: /* safe_keywords: CONTAINS  */
#line 2576 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5756 "generated/cypher_gram.c"
    break;

  case 305: /* safe_keywords: COUNT  */
#line 2577 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5762 "generated/cypher_gram.c"
    break;

  case 306: /* safe_keywords: CREATE  */
#line 2578 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5768 "generated/cypher_gram.c"
    break;

  case 307: /* safe_keywords: DELETE  */
#line 2579 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5774 "generated/cypher_gram.c"
    break;

  case 308: /* safe_keywords: DESC  */
#line 2580 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5780 "generated/cypher_gram.c"
    break;

  case 309: /* safe_keywords: DESCENDING  */
#line 2581 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5786 "generated/cypher_gram.c"
    break;

  case 310: /* safe_keywords: DETACH  */
#line 2582 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5792 "generated/cypher_gram.c"
    break;

  case 311: /* safe_keywords: DISTINCT  */
#line 2583 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5798 "generated/cypher_gram.c"
    break;

  case 312: /* safe_keywords: ELSE  */
#line 2584 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5804 "generated/cypher_gram.c"
    break;

  case 313: /* safe_keywords: ENDS  */
#line 2585 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5810 "generated/cypher_gram.c"
    break;

  case 314: /* safe_keywords: EXISTS  */
#line 2586 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5816 "generated/cypher_gram.c"
    break;

  case 315: /* safe_keywords: EXPLAIN  */
#line 2587 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5822 "generated/cypher_gram.c"
    break;

  case 316: /* safe_keywords: IN  */
#line 2588 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5828 "generated/cypher_gram.c"
    break;

  case 317: /* safe_keywords: IS  */
#line 2589 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5834 "generated/cypher_gram.c"
    break;

  case 318: /* safe_keywords: LIMIT  */
#line 2590 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5840 "generated/cypher_gram.c"
    break;

  case 319: /* safe_keywords: MATCH  */
#line 2591 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5846 "generated/cypher_gram.c"
    break;

  case 320: /* safe_keywords: MERGE  */
#line 2592 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5852 "generated/cypher_gram.c"
    break;

  case 321: /* safe_keywords: NONE  */
#line 2593 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5858 "generated/cypher_gram.c"
    break;

  case 322: /* safe_keywords: NOT  */
#line 2594 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5864 "generated/cypher_gram.c"
    break;

  case 323: /* safe_keywords: ON  */
#line 2595 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5870 "generated/cypher_gram.c"
    break;

  case 324: /* safe_keywords: OPERATOR  */
#line 2596 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5876 "generated/cypher_gram.c"
    break;

  case 325: /* safe_keywords: OPTIONAL  */
#line 2597 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5882 "generated/cypher_gram.c"
    break;

  case 326: /* safe_keywords: OR  */
#line 2598 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5888 "generated/cypher_gram.c"
    break;

  case 327: /* safe_keywords: ORDER  */
#line 2599 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5894 "generated/cypher_gram.c"
    break;

  case 328: /* safe_keywords: REDUCE  */
#line 2600 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5900 "generated/cypher_gram.c"
    break;

  case 329: /* safe_keywords: REMOVE  */
#line 2601 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5906 "generated/cypher_gram.c"
    break;

  case 330: /* safe_keywords: RETURN  */
#line 2602 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5912 "generated/cypher_gram.c"
    break;

  case 331: /* safe_keywords: SET  */
#line 2603 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5918 "generated/cypher_gram.c"
    break;

  case 332: /* safe_keywords: SINGLE  */
#line 2604 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5924 "generated/cypher_gram.c"
    break;

  case 333: /* safe_keywords: SKIP  */
#line 2605 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5930 "generated/cypher_gram.c"
    break;

  case 334: /* safe_keywords: STARTS  */
#line 2606 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5936 "generated/cypher_gram.c"
    break;

  case 335: /* safe_keywords: THEN  */
#line 2607 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5942 "generated/cypher_gram.c"
    break;

  case 336: /* safe_keywords: UNION  */
#line 2608 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5948 "generated/cypher_gram.c"
    break;

  case 337: /* safe_keywords: WHEN  */
#line 2609 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5954 "generated/cypher_gram.c"
    break;

  case 338: /* safe_keywords: VERBOSE  */
#line 2610 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5960 "generated/cypher_gram.c"
    break;

  case 339: /* safe_keywords: WHERE  */
#line 2611 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5966 "generated/cypher_gram.c"
    break;

  case 340: /* safe_keywords: WITH  */
#line 2612 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5972 "generated/cypher_gram.c"
    break;

  case 341: /* safe_keywords: XOR  */
#line 2613 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5978 "generated/cypher_gram.c"
    break;

  case 342: /* safe_keywords: YIELD  */
#line 2614 "grammar/cypher_gram.y"
                 { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5984 "generated/cypher_gram.c"
    break;

  case 343: /* conflicted_keywords: END_P  */
#line 2618 "grammar/cypher_gram.y"
              { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5990 "generated/cypher_gram.c"
    break;

  case 344: /* conflicted_keywords: FALSE_P  */
#line 2619 "grammar/cypher_gram.y"
              { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 5996 "generated/cypher_gram.c"
    break;

  case 345: /* conflicted_keywords: NULL_P  */
#line 2620 "grammar/cypher_gram.y"
              { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 6002 "generated/cypher_gram.c"
    break;

  case 346: /* conflicted_keywords: TRUE_P  */
#line 2621 "grammar/cypher_gram.y"
              { ((*yyvalp).keyword) = KEYWORD_STRDUP((YY_CAST (yyGLRStackItem const *, yyvsp)[YYFILL (0)].yystate.yysemantics.yyval.keyword)); }
#line 6008 "generated/cypher_gram.c"
    break;


#line 6012 "generated/cypher_gram.c"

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


#line 2624 "grammar/cypher_gram.y"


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
    return (Node *)makeSimpleA_Expr(AEXPR_OP,"XOR",lexpr,rexpr,location);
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
    return (Node *)makeSimpleA_Expr(AEXPR_OP, "-",make_int_const(0,location),n,location);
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
    return (Node *)makeFuncCall(func_name, exprs, COERCE_SQL_SYNTAX, location);
}
static Node *make_star_function_expr(List *func_name, List *exprs, int location)
{
    FuncCall *fn = (FuncCall *)make_function_expr(func_name,exprs,location);
    fn->agg_star = true;
    return (Node *)fn;
}
static Node *make_distinct_function_expr(List *func_name, List *exprs, int location)
{
    FuncCall *fn = (FuncCall *)make_function_expr(func_name,exprs,location);
    fn->agg_distinct = true;
    return (Node *)fn;
}

/* function to check if given string has internal alias as prefix */
static bool has_internal_default_prefix(char *str)
{
    return strncmp(AGE_DEFAULT_PREFIX, str, strlen(AGE_DEFAULT_PREFIX)) == 0;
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

    return (Node *)sub;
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
    cypher_predicate_function *pred_func;
    /* build the predicate function node */
    pred_func = make_ag_node(cypher_predicate_function);
    pred_func->kind = kind;
    pred_func->varname = extract_iter_variable_name(var);
    pred_func->expr = expr;
    pred_func->where = where;
    return (Node *)pred_func;
}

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

    return (Node *)n;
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
    cypher_reduce *reduce_node;
    reduce_node = make_ag_node(cypher_reduce);
    reduce_node->acc_varname = acc_varname;
    reduce_node->init_expr = init_expr;
    reduce_node->elem_varname = elem_varname;
    reduce_node->list_expr = list_expr;
    reduce_node->body_expr = body_expr;
    return (Node *)reduce_node;
}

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
