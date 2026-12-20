/* The only atomic.h helper musl's math code needs. */
#pragma once

#define a_clz_64(x) __builtin_clzll(x)
