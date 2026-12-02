#ifndef SLIPPI_MELEE_DEFINITIONS_H
#define SLIPPI_MELEE_DEFINITIONS_H

// !!! WIP !!!

// these are functions that exist in melee that don't have a function definition
// defined (they are linked however by the linker normally. this is mostly for
// intellisense and so you don't go scratching your head as to why something might
// be exploding...)

// the function locations can be found in "melee.link", but they are also annotated
// here as a quick reference.

/* 80325B04:strlen  */ int strlen(const char* s);
/* 80323CF4:sprintf */ int sprintf(char* s, const char* format, ...);

#endif // SLIPPI_MELEE_DEFINITIONS_H