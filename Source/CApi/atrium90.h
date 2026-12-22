/* Atrium 90 - plain C interface. Usable from C, C++, C#, Python (ctypes), Rust, Swift, ... */
#ifndef ATRIUM90_H
#define ATRIUM90_H
#if defined(_WIN32)
 #if defined(A90_EXPORTS)
  #define A90_API __declspec(dllexport)
 #else
  #define A90_API __declspec(dllimport)
 #endif
#else
 #define A90_API __attribute__((visibility("default")))
#endif
#ifdef __cplusplus
extern "C" {
#endif
typedef struct a90_engine a90_engine;

A90_API a90_engine* a90_create(double sample_rate);                 /* NULL on failure */
A90_API void        a90_destroy(a90_engine*);
A90_API void        a90_prepare(a90_engine*, double sample_rate);   /* not while processing */
A90_API void        a90_reset(a90_engine*);                         /* not while processing */

/* Real-time safe. Channels are separate buffers; in-place processing is allowed. */
A90_API void a90_process_f32(a90_engine*, const float* in_l, const float* in_r, float* out_l, float* out_r, int samples);
A90_API void a90_process_f64(a90_engine*, const double* in_l, const double* in_r, double* out_l, double* out_r, int samples);
A90_API void a90_midi(a90_engine*, const unsigned char* data, int size);
A90_API void a90_set_tempo(a90_engine*, double bpm);                /* 0 = use the preset tempo */

A90_API int         a90_param_count(void);
A90_API const char* a90_param_id(int index);
A90_API int         a90_param_index(const char* id);                /* -1 if unknown */
A90_API double      a90_param_max(int index);
A90_API double      a90_param_min(int index);
A90_API double      a90_get_param(a90_engine*, int index);
A90_API void        a90_set_param(a90_engine*, int index, double raw);

A90_API int         a90_algorithm_count(void);
A90_API const char* a90_algorithm_name(int index);
A90_API int         a90_algorithm_has_param(int algorithm, int index);
A90_API void        a90_set_algorithm(a90_engine*, int algorithm);  /* keeps parameters, drops patches */

A90_API int         a90_preset_count(void);
A90_API const char* a90_preset_name(int index);
A90_API const char* a90_preset_info(int index);                     /* preset in the text format */
A90_API int         a90_load_preset(a90_engine*, int index);        /* 1 = ok */
A90_API int         a90_load_preset_text(a90_engine*, const char* text);
#ifdef __cplusplus
}
#endif
#endif
