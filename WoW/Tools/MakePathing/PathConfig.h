#ifndef WOW_TOOLS_MAKEPATHING_PATHCONFIG_H
#define WOW_TOOLS_MAKEPATHING_PATHCONFIG_H

// The settings and constants of the tool as a list, for MakePathing -c and WowEdit's Generate Pathing.

#include <cstdint>

// Kept of models that no tile needs right now
static const uint64_t PATH_MODEL_MEMORY = 512 * 1024 * 1024;
static const uint32_t PATH_MAX_THREADS = 64;

// To the standard output: a line with the name of a section, then for each of its entries a tab, the name in the code, a
// tab, the value, a tab and what it is. Those that depend on the version are CPathMapObj::SetVersion's.
void PathConfigPrint(uint32_t threads);

#endif
