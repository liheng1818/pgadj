/* A Bison parser, made by GNU Bison 3.8.2.  */

/* Skeleton interface for Bison GLR parsers in C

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

#ifndef YY_CYPHER_YY_SRC_INCLUDE_PARSER_CYPHER_GRAM_DEF_H_INCLUDED
# define YY_CYPHER_YY_SRC_INCLUDE_PARSER_CYPHER_GRAM_DEF_H_INCLUDED
/* Debug traces.  */
#ifndef YYDEBUG
# define YYDEBUG 0
#endif
#if YYDEBUG
extern int cypher_yydebug;
#endif

/* Token kinds.  */
#ifndef YYTOKENTYPE
# define YYTOKENTYPE
  enum yytokentype
  {
    YYEMPTY = -2,
    YYEOF = 0,                     /* "end of file"  */
    YYerror = 256,                 /* error  */
    YYUNDEF = 257,                 /* "invalid token"  */
    INTEGER = 258,                 /* INTEGER  */
    DECIMAL = 259,                 /* DECIMAL  */
    STRING = 260,                  /* STRING  */
    IDENTIFIER = 261,              /* IDENTIFIER  */
    PARAMETER = 262,               /* PARAMETER  */
    BQIDENT = 263,                 /* BQIDENT  */
    OP = 264,                      /* OP  */
    CHAR = 265,                    /* CHAR  */
    NOT_EQ = 266,                  /* NOT_EQ  */
    LT_EQ = 267,                   /* LT_EQ  */
    GT_EQ = 268,                   /* GT_EQ  */
    DOT_DOT = 269,                 /* DOT_DOT  */
    TYPECAST = 270,                /* TYPECAST  */
    PLUS_EQ = 271,                 /* PLUS_EQ  */
    ALL = 272,                     /* ALL  */
    ANALYZE = 273,                 /* ANALYZE  */
    AND = 274,                     /* AND  */
    ANY_P = 275,                   /* ANY_P  */
    AS = 276,                      /* AS  */
    ASC = 277,                     /* ASC  */
    ASCENDING = 278,               /* ASCENDING  */
    BY = 279,                      /* BY  */
    CALL = 280,                    /* CALL  */
    CASE = 281,                    /* CASE  */
    COALESCE = 282,                /* COALESCE  */
    CONTAINS = 283,                /* CONTAINS  */
    COUNT = 284,                   /* COUNT  */
    CREATE = 285,                  /* CREATE  */
    DELETE = 286,                  /* DELETE  */
    DESC = 287,                    /* DESC  */
    DESCENDING = 288,              /* DESCENDING  */
    DETACH = 289,                  /* DETACH  */
    DISTINCT = 290,                /* DISTINCT  */
    ELSE = 291,                    /* ELSE  */
    END_P = 292,                   /* END_P  */
    ENDS = 293,                    /* ENDS  */
    EXISTS = 294,                  /* EXISTS  */
    EXPLAIN = 295,                 /* EXPLAIN  */
    FALSE_P = 296,                 /* FALSE_P  */
    IN = 297,                      /* IN  */
    IS = 298,                      /* IS  */
    LIMIT = 299,                   /* LIMIT  */
    MATCH = 300,                   /* MATCH  */
    MERGE = 301,                   /* MERGE  */
    NONE = 302,                    /* NONE  */
    NOT = 303,                     /* NOT  */
    NULL_P = 304,                  /* NULL_P  */
    ON = 305,                      /* ON  */
    OPERATOR = 306,                /* OPERATOR  */
    OPTIONAL = 307,                /* OPTIONAL  */
    OR = 308,                      /* OR  */
    ORDER = 309,                   /* ORDER  */
    REDUCE = 310,                  /* REDUCE  */
    REMOVE = 311,                  /* REMOVE  */
    RETURN = 312,                  /* RETURN  */
    SET = 313,                     /* SET  */
    SINGLE = 314,                  /* SINGLE  */
    SKIP = 315,                    /* SKIP  */
    STARTS = 316,                  /* STARTS  */
    THEN = 317,                    /* THEN  */
    TRUE_P = 318,                  /* TRUE_P  */
    UNION = 319,                   /* UNION  */
    UNWIND = 320,                  /* UNWIND  */
    VERBOSE = 321,                 /* VERBOSE  */
    WHEN = 322,                    /* WHEN  */
    WHERE = 323,                   /* WHERE  */
    WITH = 324,                    /* WITH  */
    XOR = 325,                     /* XOR  */
    YIELD = 326,                   /* YIELD  */
    UNARY_MINUS = 327,             /* UNARY_MINUS  */
    EQ_TILDE = 328,                /* EQ_TILDE  */
    ACCESS_PATH = 329              /* ACCESS_PATH  */
  };
  typedef enum yytokentype yytoken_kind_t;
#endif

/* Value type.  */
#if ! defined YYSTYPE && ! defined YYSTYPE_IS_DECLARED
union YYSTYPE
{
#line 94 "src/backend/cypher_gram.y"

    /* types in cypher_yylex() */
    int integer;
    char *string;
    const char *keyword;

    /* extra types */
    bool boolean;
    Node *node;
    List *list;
    struct {
        List *on_match;
        List *on_create;
    } merge_actions;

#line 149 "src/include/parser/cypher_gram_def.h"

};
typedef union YYSTYPE YYSTYPE;
# define YYSTYPE_IS_TRIVIAL 1
# define YYSTYPE_IS_DECLARED 1
#endif

/* Location type.  */
#if ! defined YYLTYPE && ! defined YYLTYPE_IS_DECLARED
typedef struct YYLTYPE YYLTYPE;
struct YYLTYPE
{
  int first_line;
  int first_column;
  int last_line;
  int last_column;
};
# define YYLTYPE_IS_DECLARED 1
# define YYLTYPE_IS_TRIVIAL 1
#endif



int cypher_yyparse (ag_scanner_t scanner, cypher_yy_extra *extra);

#endif /* !YY_CYPHER_YY_SRC_INCLUDE_PARSER_CYPHER_GRAM_DEF_H_INCLUDED  */
