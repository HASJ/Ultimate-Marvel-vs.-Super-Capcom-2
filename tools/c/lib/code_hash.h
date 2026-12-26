/* code_hash: the content hash of a file, byte for byte or as C code, where comments and blanks are reduced so that an
 * edit of a comment leaves the hash as it was.
 *
 * The rule is that two texts that could compile differently never hash alike; a difference too many only costs a rerun.
 * So a text the reader cannot be sure of (code_hash.c lists them) is hashed byte for byte instead. One thing no reader of
 * a single file can see: a macro from another file that uses the line number.
 *
 * It is also compiled into the host tools of the port build (host/CMakeLists.txt): it may use util.h and sha256.h, and
 * nothing else of the library. A program that uses it links sha256.c and its hash library. */
#ifndef MVC2TOOLS_CODE_HASH_H
#define MVC2TOOLS_CODE_HASH_H

#include <stdbool.h>
#include <stddef.h>

typedef enum { CODE_HASH_EXACT, CODE_HASH_CODE } CodeHashKind;

/* The hash of a text as code: 64 lowercase hex digits and a NUL. Always true: a text it cannot reduce gets the hash of
 * its bytes, marked so that it equals no reduced text's. */
bool code_hash_text(const char *text, size_t len, char hex[65]);
/* The hash of a file: CODE_HASH_EXACT is the SHA-256 of its bytes, CODE_HASH_CODE is code_hash_text of them. False, with
 * hex "", when the file cannot be opened or read. The path is UTF-8. */
bool code_hash_file(const char *path_utf8, CodeHashKind kind, char hex[65]);
/* CODE_HASH_CODE for a name that ends in .c, .h, .cpp, .hpp or .inc (lowercase), CODE_HASH_EXACT for any other. */
CodeHashKind code_hash_kind_of(const char *path);

#endif
