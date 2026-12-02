#ifndef __HOST_INCLUDE_NUTTX_COMPILER_H
#define __HOST_INCLUDE_NUTTX_COMPILER_H

#ifndef FAR
#  define FAR
#endif

#ifndef OK
#  define OK 0
#endif

#ifndef NEAR
#  define NEAR
#endif

#ifndef CODE
#  define CODE
#endif

#ifndef DSEG
#  define DSEG
#endif

#ifndef UNUSED
#  define UNUSED(a) ((void)(1 || &(a)))
#endif

#ifndef inline_function
#  define inline_function inline
#endif

#ifndef always_inline_function
#  if defined(__GNUC__) || defined(__clang__)
#    define always_inline_function __attribute__((always_inline)) inline
#  else
#    define always_inline_function inline
#  endif
#endif

#ifndef noinline_function
#  if defined(__GNUC__) || defined(__clang__)
#    define noinline_function __attribute__((noinline))
#  else
#    define noinline_function
#  endif
#endif

#ifndef weak_data
#  if defined(__GNUC__) || defined(__clang__)
#    define weak_data __attribute__((weak))
#  else
#    define weak_data
#  endif
#endif

#ifndef weak_function
#  if defined(__GNUC__) || defined(__clang__)
#    define weak_function __attribute__((weak))
#  else
#    define weak_function
#  endif
#endif

#ifndef unused_data
#  if defined(__GNUC__) || defined(__clang__)
#    define unused_data __attribute__((unused))
#  else
#    define unused_data
#  endif
#endif

#ifndef unused_code
#  if defined(__GNUC__) || defined(__clang__)
#    define unused_code __attribute__((unused))
#  else
#    define unused_code
#  endif
#endif

#ifndef used_data
#  if defined(__GNUC__) || defined(__clang__)
#    define used_data __attribute__((used))
#  else
#    define used_data
#  endif
#endif

#ifndef used_code
#  if defined(__GNUC__) || defined(__clang__)
#    define used_code __attribute__((used))
#  else
#    define used_code
#  endif
#endif

#ifndef aligned_data
#  if defined(__GNUC__) || defined(__clang__)
#    define aligned_data(n) __attribute__((aligned(n)))
#  else
#    define aligned_data(n)
#  endif
#endif

#ifndef predict_true
#  if defined(__GNUC__) || defined(__clang__)
#    define predict_true(x) __builtin_expect(!!(x), 1)
#    define predict_false(x) __builtin_expect(!!(x), 0)
#  else
#    define predict_true(x) (x)
#    define predict_false(x) (x)
#  endif
#endif

#endif /* __HOST_INCLUDE_NUTTX_COMPILER_H */
