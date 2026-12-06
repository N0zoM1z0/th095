#pragma once

// Legacy declaration spellings. Exact and normal build the same globals and
// initializers; use ordinary C++ declarations for new code.
#define DIFFABLE_EXTERN(type, name) extern type name;
#define DIFFABLE_EXTERN_ARRAY(type, size, name) extern type name[size];
#define DIFFABLE_STATIC(type, name) type name;
#define DIFFABLE_STATIC_ARRAY(type, size, name) type name[size];
#define DIFFABLE_STATIC_ASSIGN(type, name) type name
#define DIFFABLE_STATIC_ARRAY_ASSIGN(type, size, name) type name[size]
