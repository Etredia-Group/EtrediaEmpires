#ifndef ETREDIAEMPIRES_ARCHITECTURE_HPP
#define ETREDIAEMPIRES_ARCHITECTURE_HPP

#if defined(_MSC_VER)
    #include <intrin.h>
#elif defined(__x86_64__) || defined(__i386__)
    #include <immintrin.h>
#endif

#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)

#define PAUSE _mm_pause()

#elif defined(_M_ARM64)

#define PAUSE __yield()

#elif defined(__aarch64__)

#define PAUSE asm volatile("yield" ::: "memory")

#endif

#endif //ETREDIAEMPIRES_ARCHITECTURE_HPP
