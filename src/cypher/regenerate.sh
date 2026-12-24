#!/bin/bash
# Generated sources are shipped for PGXS builds. Run only after editing grammar.
set -eu
cd "$(dirname "$0")"
mkdir -p generated/parser
flex -o generated/ag_scanner.c grammar/ag_scanner.l
bison -o generated/cypher_gram.c --defines=generated/parser/cypher_gram_def.h grammar/cypher_gram.y
