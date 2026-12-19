// MIT License
//
// Copyright (c) 2021 Kai Zhu
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.


// LINT_C_FILE


#if !defined(SRC_SQLMATH_H2)
#define SRC_SQLMATH_H2


/*
file sqlmath_h - start
*/


#define NAPI_VERSION 6
#if defined(SRC_SQLITE_BASE_C2)
#   undef SRC_SQLITE_BASE_C2
#endif                          // SRC_SQLITE_BASE_C2
#if defined(_WIN32)
#   include <windows.h>
#else
#   include <dlfcn.h>
#   include <unistd.h>
#   include <zlib.h>
#endif                          // _WIN32


#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sqlmath_external_sqlite.c"
#include "./sqlmath_base.h"



#define JSBATON_ARGC            8
#define JSBATON_OFFSET_ALL      512
#define JS_MAX_SAFE_INTEGER     0x1fffffffffffffLL
#define JS_MIN_SAFE_INTEGER     -0x1fffffffffffffLL
#define SIZEOF_BLOB_MAX         1000000000
#define SIZEOF_ERRMSG           80
#define SIZEOF_FUNCNAME         16
#define SQLITE_DATATYPE_BLOB            0x04
#define SQLITE_DATATYPE_EXTERNALBUFFER          0x71
#define SQLITE_DATATYPE_FLOAT           0x02
#define SQLITE_DATATYPE_INTEGER         0x01
#define SQLITE_DATATYPE_INTEGER_0       0x00
#define SQLITE_DATATYPE_INTEGER_1       0x21
#define SQLITE_DATATYPE_NULL            0x05
#define SQLITE_DATATYPE_TEXT            0x03
#define SQLITE_DATATYPE_TEXT_0          0x13
#define SQLITE_RESPONSETYPE_LASTVALUE   2


#define LGBM_EVAL_BUF_LEN_MAX 16
#define LGBM_EVAL_OUT_LEN_MAX 8
#define LGBM_PARAM_BUF_LEN_MAX 1024
#define MATH_MAX(aa, bb) (((aa) < (bb)) ? (bb) : (aa))
#define MATH_MIN(aa, bb) (((aa) > (bb)) ? (bb) : (aa))
#define MATH_PI 3.141592653589793238463
#define SQLITE_COLUMNTYPE_INTEGER_BIG   11
#define SQLITE_COLUMNTYPE_TEXT_BIG      13
#define SQLITE_ERROR_DATATYPE_INVALID   0x10003
#define SQLITE_ERROR_JSON_ARRAY_INVALID 0x71
#define SQLITE_ERROR_ZSQL_NULL          0x10004
#define SQLMATH_API
#define SQLMATH_FUNC
#define UNUSED_PARAMETER(x) ((void)(x))


#if !defined(SQLITE_MAX_FUNCTION_ARG)
#   define SQLITE_MAX_FUNCTION_ARG 1000
#endif                          // SQLITE_MAX_FUNCTION_ARG


// Allocate only for xStep (nhead > 0). xValue/xFinal/xInverse pass nhead=0 and
// must NOT create a context - allocating there pins nhead to 0 for the life of
// the aggregate, which aliases doublewinHead() onto doublewinBody().
#define DOUBLEWIN_AGGREGATE_CONTEXT(nhead) \
    Doublewin **dblwinAgg = (Doublewin **) sqlite3_aggregate_context(context, \
        (nhead) == 0 ? 0 : sizeof(*dblwinAgg)); \
    if (trueAlways() && (nhead) > 0 && (dblwinAgg == NULL || \
        doublewinAggmalloc(dblwinAgg, (nhead)) != SQLITE_OK)) { \
        sqlite3_result_error_nomem(context); \
        return; \
    } \
    double dblwinNull[32] = { 0 }; \
    Doublewin *dblwin = dblwinAgg != NULL && *dblwinAgg != NULL ? *dblwinAgg \
        : (Doublewin *) dblwinNull; \
    double *dblwin_body = doublewinBody(dblwin); \
    double *dblwin_head = doublewinHead(dblwin); \
    UNUSED_PARAMETER(dblwin_body); \
    UNUSED_PARAMETER(dblwin_head);

#define DOUBLEWIN_AGGREGATE_PUSH(xx) \
    if (doublewinAggpush(dblwinAgg, xx) != SQLITE_OK) { \
        sqlite3_result_error_nomem(context); \
        return; \
    } \
    dblwin = *dblwinAgg; \
    dblwin_body = doublewinBody(dblwin); \
    dblwin_head = doublewinHead(dblwin);

// This function will, if <errcode> is not ok, set <baton>->errmsg and goto
// catch_error.
#define JSBATON_ASSERT_OK() \
    if (jsbatonAssertOk(baton, db, errcode)) { \
        goto catch_error; \
    }

// This function will, if lgbm_dlopen() was never called, error instead of
// calling a NULL function-pointer, which segfaults [2026-11-29].
// return, not goto catch_error: 3 cleanups free through LGBM pointers still
// NULL [review 2026-11-30]; every site asserts before allocating.
// r2 2026-12-18: test the LAST pointer LGBM_dlsym() sets (sqlmath_base.h),
// not lgbm_library - a non-lgbm lib or a load in progress leaves it NULL.
#define LGBM_ASSERT_DLOPEN() \
    if (LGBM_GetMaxThreads == NULL) { \
        sqlite3_result_error(context, \
            "lgbm - library not loaded - call lgbm_dlopen() first", -1); \
        return; \
    }

#define LGBM_ASSERT_OK() \
    if (errcode) { \
        sqlite3_result_error(context, LGBM_GetLastError(), -1); \
        goto catch_error; \
    }

// This function will if <cond> is falsy, terminate process with <msg>.
#define NAPI_ASSERT_FATAL(cond, msg) \
    if (!(cond)) { \
        napi_fatal_error(__func__, NAPI_AUTO_LENGTH , msg, NAPI_AUTO_LENGTH); \
    }

// This function will assert <errcode> == napi_ok in <env>.
#define NAPI_ASSERT_OK() \
    if (0 != napiAssertOk(env, __func__, __FILE__, __LINE__, errcode)) { \
        return NULL; \
    }

#define NAPI_PARSE_ARGV(funcname, argc0) \
    Jsbaton *baton = NULL; \
    int errcode = 0; \
    napi_value argv[argc0] = { 0 }; \
    size_t argc = argc0; \
    errcode = napi_get_cb_info(env, info, &argc, argv, NULL, NULL); \
    NAPI_ASSERT_OK(); \
    if (argc != argc0) { \
        napi_throw_error(env, NULL, \
            "sqlmath._" #funcname " - expected " #argc0 " arguments"); \
        return NULL; \
    } \
    errcode = \
        napi_get_arraybuffer_info(env, argv[0], (void **) &baton, &argc); \
    NAPI_ASSERT_OK();

#define NAPI_CREATE_FUNCTION(func) \
    {"_" #func, NULL, func, NULL, NULL, NULL, napi_default, NULL}

#define PY_ARG_PARSE(bufc, ...) \
    Jsbaton *baton = NULL; \
    Py_buffer pybuf[bufc] = { 0 }; \
    if (!PyArg_ParseTuple(__VA_ARGS__)) { \
        return NULL; \
    } \
    baton = pybuf->buf; \
    PyBuffer_Release(pybuf);

#define SQLITE3_AGGREGATE_CONTEXT(type) \
    type *agg = (type *) sqlite3_aggregate_context(context, sizeof(*agg)); \
    if (agg == NULL) { \
        sqlite3_result_error_nomem(context); \
        return; \
    }

#define SQL_CREATE_FUNC1(func, argc, flag) \
    errcode = sqlite3_create_function(db, #func, argc, \
        flag | SQLITE_DIRECTONLY | SQLITE_UTF8, NULL, \
        sql1_##func##_func, NULL, NULL); \
    if (errcode) { \
        return errcode; \
    }

#define SQL_CREATE_FUNC2(func, argc, flag) \
    errcode = sqlite3_create_function(db, #func, argc, \
        flag | SQLITE_DIRECTONLY | SQLITE_UTF8, NULL, \
        NULL, sql2_##func##_step, sql2_##func##_final); \
    if (errcode) { \
        return errcode; \
    }

#define SQL_CREATE_FUNC3(func, argc, flag) \
    errcode = sqlite3_create_window_function(db, #func, argc, \
        flag | SQLITE_DIRECTONLY | SQLITE_UTF8, NULL, \
        sql3_##func##_step, sql3_##func##_final, \
        sql3_##func##_value, sql3_##func##_inverse, NULL); \
    if (errcode) { \
        return errcode; \
    }

#define STR99_ALLOCA(str99) \
    sqlite3_str __##str99 = { 0 }; \
    sqlite3_str *str99 = &__##str99; \
    str99->mxAlloc = SIZEOF_BLOB_MAX;

#define STR99_RESULT_ERROR(str99) \
    errcode = sqlite3_str_errcode(str99); \
    if (errcode == SQLITE_ERROR_JSON_ARRAY_INVALID) { \
        sqlite3_str_reset(str99); \
        sqlite3_result_error(context, \
            "str99ArrayAppendJsonarray - invalid JSON array", -1); \
        goto catch_error; \
    } \
    if (errcode) { \
        sqlite3_str_reset(str99); \
        sqlite3_result_error_code(context, errcode); \
        goto catch_error; \
    }

// file sqlmath_h - sqlite3


// *INDENT-OFF*
typedef uint32_t u32;
typedef uint8_t u8;


// file sqlmath_h - db
typedef struct Jsbuffer {
    int64_t buf;
    int64_t len;
} Jsbuffer;
typedef struct Jsbaton {
    int32_t nallc;              // offset 000-004
    int32_t nused;              // offset 004-008
    char funcname[SIZEOF_FUNCNAME];     // offset 008-024
    int64_t napi_argv;          // offset 024-032
    int64_t napi_deferred;      // offset 032-040
    int64_t napi_work;          // offset 040-048
    char errmsg[SIZEOF_ERRMSG]; // offset 048-128
    int64_t argv[JSBATON_ARGC]; // offset 128-192
    Jsbuffer bufv[JSBATON_ARGC];        // offset 192-320
} Jsbaton;
// Bind data starts at JSBATON_OFFSET_ALL; header must fit before it.
typedef char JsbatonFitsOffsetAll[(sizeof(Jsbaton) <= JSBATON_OFFSET_ALL)
    ? 1 : -1];
SQLMATH_API void dbCall(
    Jsbaton * baton
);
SQLMATH_API void dbClose(
    Jsbaton * baton
);
SQLMATH_API int dbDlopen(
    sqlite3_context * context,
    const char *filename,
    void **library
);
SQLMATH_API void dbExec(
    Jsbaton * baton
);
SQLMATH_API void dbFileLoad(
    Jsbaton * baton
);
SQLMATH_API void dbNoop(
    Jsbaton * baton
);
SQLMATH_API void dbOpen(
    Jsbaton * baton
);


// file sqlmath_h - doublewin
typedef struct Doublewin {
    double alloc;               // allocated size in bytes
    double nbody;               // number of body elements
    double nhead;               // number of head elements
    //
    double ncol;                // number of columns
    double waa;                 // window-position-left
    double wnn;                 // window-mode
} Doublewin;
SQLMATH_API void doublewinAggfree(
    Doublewin ** dblwinAgg
);
SQLMATH_API int doublewinAggmalloc(
    Doublewin ** dblwinAgg,
    const int nhead
);
SQLMATH_API int doublewinAggpush(
    Doublewin ** dblwinAgg,
    const double xx
);
SQLMATH_API double *doublewinBody(
    const Doublewin * dblwin
);
SQLMATH_API double *doublewinHead(
    const Doublewin * dblwin
);


// file sqlmath_h - idate
#define SQL1_IDATE_FUNC(func, typeFrom, typeTo) \
    sql1_##func##_func( \
        sqlite3_context * context, \
        int argc, \
        sqlite3_value ** argv \
    ) { \
        sql1_idatefromto_func0(context, argc, argv, typeFrom, typeTo); \
    }
/*
** A structure for holding a single date and time.
*/
typedef struct DateTime {
    sqlite3_int64 iJD;  /* The julian day number times 86400000 */
    int Y, M, D;        /* Year, month, and day */
    int h, m;           /* Hour and minutes */
    int tz;             /* Timezone offset in minutes */
    double s;           /* Seconds */
    char validJD;       /* True (1) if iJD is valid */
    char validYMD;      /* True (1) if Y,M,D are valid */
    char validHMS;      /* True (1) if h,m,s are valid */
    char nFloor;            /* Days to implement "floor" */
    unsigned rawS      : 1; /* Raw numeric value stored in s */
    unsigned isError   : 1; /* An overflow has occurred */
    unsigned useSubsec : 1; /* Display subsecond precision */
    unsigned isUtc     : 1; /* Time is known to be UTC */
    unsigned isLocal   : 1; /* Time is known to be localtime */
} DateTime;
SQLITE_API int sqlite3_isDate2(
    sqlite3_context * context,
    const int argc,
    sqlite3_value ** argv,
    DateTime * dt,
    const int typeFrom
);


// file sqlmath_h - str99
/*
** An objected used to accumulate the text of a string where we
** do not necessarily know how big the string will be in the end.
*/
struct sqlite3_str {
  sqlite3 *db;         /* Optional database for lookaside.  Can be NULL */
  char *zText;         /* The string collected so far */
  u32  nAlloc;         /* Amount of space allocated in zText */
  u32  mxAlloc;        /* Maximum allowed allocation.  0 for no malloc usage */
  u32  nChar;          /* Length of the string so far */
  u8   accError;       /* SQLITE_NOMEM or SQLITE_TOOBIG */
  u8   printfFlags;    /* SQLITE_PRINTF flags below */
};


// *INDENT-ON*


SQLITE_API void str99JsonAppendText(
    sqlite3_str * str99,
    const char *zIn,
    u32 nn
);
SQLMATH_API void str99ArrayAppendDouble(
    sqlite3_str * str99,
    const double xx
);
SQLMATH_API void str99ArrayAppendJsonarray(
    sqlite3_str * str99,
    const char *json,
    int nn
);
SQLMATH_API void str99ResultBlob(
    sqlite3_str * str99,
    sqlite3_context * context
);
SQLMATH_API void str99ResultText(
    sqlite3_str * str99,
    sqlite3_context * context
);


// file sqlmath_h - SQLMATH_API
SQLMATH_API int doubleSign(
    const double aa
);

SQLMATH_API void doublearrayResult(
    sqlite3_context * context,
    const double *arr,
    const int nn,
    void (*xDel) (void *)       // NOLINT
);

SQLMATH_API int jsbatonAssertOk(
    Jsbaton * baton,
    sqlite3 * db,
    int errcode
);

SQLMATH_API char *jsbatonGetErrmsg(
    Jsbaton * baton
);

SQLMATH_API char *jsbatonGetString(
    Jsbaton * baton,
    int argi
);

SQLMATH_API void jsbatonSetErrmsg(
    Jsbaton * baton,
    const char *format,
    ...
);

SQLMATH_API void jsonResultDoublearray(
    sqlite3_context * context,
    const double *arr,
    int nn
);

SQLMATH_API void sqlite3_result_double_or_null(
    sqlite3_context * context,
    const double xx
);

SQLMATH_API void sqlite3_result_error2(
    sqlite3_context * context,
    const char *template,
    ...                         // NOLINT
);

SQLMATH_API double sqlite3_value_double_or_nan(
    sqlite3_value * arg
);

SQLMATH_API double sqlite3_value_double_or_prev(
    sqlite3_value * arg,
    double *previous
);
/*
file sqlmath_h - end
*/


/*
file sqlmath_base - start
*/
#if defined(SRC_SQLMATH_BASE_C2)


// REVIEWED 2026-12-18 review loop r30, LOW-only, LOOP DONE (r29, r30): every
// row vs a two-pass JS recompute, 8 days x 390 + 1000 interday, rel <= 1e-11;
// r24 resync, r25 clamp, r15 sine target hold. KEPT: lee NULL on exact-flat
// window (mee 0); betadog reads no lee.
// REVIEWED 2026-12-18 review loop r29, fresh read, LOW-only: macros, scalars,
// str99, gzip, glue. KEPT: *_EXTRACT read the index as 32-bit (2^32 wraps);
// CASTTEXTOREMPTY(blob) stops at NUL; gzip "NULL" message on empty input;
// gzip ignores trailing bytes; WSF_XX/YY(ii) unparenthesized. test.mjs: SQUARED
// at -1, RANDOM1 mean.
// REVIEWED 2026-12-18 review loop r28, js-to-c boundary, LOW-only: ~40
// betadog call shapes correct. KEPT: sparse bindList shifts binds; empty view
// binds NULL; mid-text blank line is a row; NUL cuts sql; json import > 2^53
// rounds; a 0-row last statement returns an earlier table. test.mjs FIXED:
// SQUARED, RANDOM1, gzip magic were unpinned.
// REVIEWED 2026-12-18 review loop r27, IDATE family, LOW-only: 4,000 random
// rows vs Date.UTC and 66 edge cases, 0 off. KEPT: Feb 31 passes a non-YMD
// modifier unnormalized (sqlite gate); ms rounding; 8-digit IDATEADD truncates.
// test.mjs KEPT: lgbm feature_importances unpinned (feeds a_ml_frnk, which
// decides nothing); dbExecProfile output unasserted (stderr diagnostic).
// REVIEWED 2026-12-18 review loop r26, sine stage, LOW-only. KEPT: a tick
// leaving a frozen window leaves vyy ~6e-16 > 0, so saa ~1e-8 passes isnormal
// and predict_cos fits noise until resync; a 1e-9*|myy| floor does not guard
// betadog's near-zero pcli, dvwi, dmci, which are never frozen; a real floor
// needs a new field.
// REVIEWED 2026-12-18 review loop r25: r24 resync verified for its 1 caller;
// 269,820-row frozen-input fuzz, |lxy| <= 1; FIXED vyy clamp; no dead code.
// REVIEWED 2026-12-18 review loop r24, numeric: 20k-row random walk near 500
// within 5e-10 of two-pass; FIXED resync mean (frozen y gave |lxy| 3.4).
// KEPT: quantile2 (1-f)*a + f*b 1 ulp outside on ties, q 0.25/0.75 exact.
// REVIEWED 2026-12-18 review loop r23, LOW-only: 150 forced mid-scan aborts
// per aggregate, RSS flat; async baton lifetime, one-db concurrency and
// close-while-busy clean. KEPT: trainfromtable_final training on an aborted
// scan (xFinal cannot tell abort); predictfortable_final dlopen on empty.
// REVIEWED 2026-12-18 review loop r21, LOW-only, KEPT: roundorzero passing
// +-inf (betadog cannot make inf); coinflip_extract without a blob check.
// REVIEWED 2026-12-18 review loop r20, REJECTED: cutting doublewinAggpush's
// realloc memset - unread today (grep), but it keeps any future read past
// nbody a reproducible 0, not garbage. KEPT: or_prev's unused return.
// REVIEWED 2026-12-18 review loop r19: win_sinefit2 dblwin->ncol store CUT
// (step-local ncol); Doublewin.ncol now lgbm trainfromtable only. KEPT: the
// RC macro; sinefit_extract's lower-bound size check (pre-r16 blobs are
// rebuilt each taskStep1; never hot-swap the addon mid-session).
// REVIEWED 2026-12-18 review loop r18: quantile2 ncol CUT (nhead / 2);
// dbExec char runs merged. KEPT: coinflip2 step and inverse decode
// duplication; quantile2 leading NULL as 0 (or_prev by design); trainfromtable
// SetField leak (unreachable, r1); dbDlopen intptr_t (no 32-bit build).
// test.mjs KEPT: dbBind and dbNoop duplicate rows (test.py mirror parity,
// python loop later); dbTableXxx smoke imports (see owner note).
// REVIEWED 2026-12-18 review loop r17: STR99_RESULT_ERROR's empty-str99
// arm CUT - str99ResultBlob already gives NULL. KEPT: doubleSign's ternary;
// the bindByKey prefix loop.
// REVIEWED 2026-12-18 review loop r15, KEPT: doublearray_jsonto at %!.15g
// (test.mjs asserts its text; betadog unused); nnn=2 sine on rounding noise
// (outside every reader); predict_cos 1 on a failed fit (NOT NULL readers);
// the vxx guard terms in winSinefitSnr.
// REVIEWED 2026-12-18 review loop r14, KEPT: dbOpen leaks the handle a failed
// open returns; dbFileLoad reads pInMemory errcode without its mutex (a
// concurrent exec unshown); SppPick tmp/rr scope and spp2 fmod (exact-value
// lock); window-mode vrr form (vrr CUT r16).
// REVIEWED 2026-12-18 review loop r12, KEPT: the SRC_SQLITE_BASE_C2 #undef
// guard and SQLITE_MAX_FUNCTION_ARG #ifndef; idate's implied range terms;
// commented-out debug fprintfs; refitlast trusting columns 1+ nnn (IEEE only).
// REVIEWED 2026-12-18 review loop r11, KEPT: the sinefit-blob type checks in
// sinefit_extract and refitlast (a validation choice); columntype's repeated
// 0 -> INTEGER. OVERTURNED r15: %!.15g for REAL in dbExec json, now %!.17g.
// REVIEWED 2026-12-18 review loop r8, KEPT: predictfortable_final's checked
// LGBM_FastConfigFree and LGBM_BoosterFree ("cannot fail" was recalled, not
// read from lightgbm's source); random1's epsilon grid; roundorzero's empty
// arm; sqlite3_db_mutex on a NULL db (js never passes one).
// REVIEWED 2026-12-18 review loop r7, KEPT: winSinefitSnr's !isfinite(spp)
// reset - judged dead by reasoning over overflow paths, unrun, and it feeds
// betadog features; coinflip_extract's (int) cast of a crafted blob (a
// double result changes typeof for betadog); NAPI_PARSE_ARGV reusing argc.
// REVIEWED 2026-12-18 review loop r6, KEPT: stale errmsg when bindList
// malloc fails; lenient str99ArrayAppendJsonarray (test.mjs asserts it);
// dbDlopen busy flag not atomic (dlopen is refcounted); empty-frame NULL in
// quantile2 vs empty blob in coinflip2 and sinefit2.
// REVIEWED 2026-12-18 review loop r5, KEPT: dbClose and dbFileLoad's
// goto-next-line asserts; column_name NULL on oom only; "out of memory" at
// the 1 GB window cap; misaligned blob reads (fine on x86-64 and arm64);
// predictfortable's zeroed data[]; jspromiseCreate's reference leak when
// napi_create_promise fails (a fix adds a branch).
// REVIEWED 2026-12-18 review loop r4, KEPT: dbFileLoad's errstr-only
// message (code is right); AggLgbmPredict.result[256] (betadog models are
// binary or regression); PyBaton re-init leak (constructed once each).
// REVIEWED 2026-12-18 review loop r3, KEPT: roundorzero's +0.5 cast (a
// rounding change on 2^-53 ties, not worth the risk); refitlast's
// blob0 == NULL before the size check (message only); unchecked bufi (js
// and py bound it); gzip_compress of x'' errors (nothing compresses empty).
// REVIEWED 2026-12-18 review loop r2, KEPT: the blob0 == NULL checks
// (zeroblob expansion can OOM); the lgbm param-copy dedupe loop; idate's
// else-if chain - a struct table is mangled by indent's -bfde run. CHANGED:
// stdev is aggregate-only, LGBM_ASSERT_DLOPEN tests the last dlsym, python
// memoryview arg is "y*iy*", refitlast checks wbb before malloc.
// REVIEWED 2026-12-18 review loop r1, KEPT: trueAlways() (silences a
// constant-condition warning in DOUBLEWIN_AGGREGATE_CONTEXT); lgbm eval
// print (the only train-progress readout, eval_step); helpers with one
// caller (c, not the shell rule); ffi-boundary NULL guards (zSql, baton,
// bind default); gzip size checks (SQLITE_MAX_LENGTH is compile-time);
// if (1) scopes in winSinefitSnr; jspromiseCreate's one-work-item guard
// (its resets were not traced); sinefit keys gyy, lyy, mxe (test.mjs
// asserts them), predict_cnr (docs cite it). LEAVE: dbOpen and
// LGBM_DatasetSetField leaks, each fix +1 branch. CUT: sha256, coinflip
// biasmax, biastail, moe95, stdev; sinefit grr; trainfromtable reference.
static inline int trueAlways(
) {
    return 1;
}


// file sqlmath_base - SQLMATH_API

// SQLMATH_API db - start
SQLMATH_API void dbCall(
    Jsbaton * baton
) {
// This function will call c-function dbXxx() with given <funcname>.
    char *funcname = baton->funcname;
    if (strcmp(funcname, "_dbClose") == 0) {
        dbClose(baton);
    } else if (strcmp(funcname, "_dbExec") == 0) {
        dbExec(baton);
    } else if (strcmp(funcname, "_dbFileLoad") == 0) {
        dbFileLoad(baton);
    } else if (strcmp(funcname, "_dbNoop") == 0) {
        dbNoop(baton);
    } else if (strcmp(funcname, "_dbOpen") == 0) {
        dbOpen(baton);
    } else {
        jsbatonSetErrmsg(baton, "sqlmath._dbCall - invalid funcname '%s'",
            funcname);
    }
}

SQLMATH_API void dbClose(
    Jsbaton * baton
) {
// int sqlite3_close_v2(sqlite3*);
    // declare var
    int errcode = 0;
    sqlite3 *db = (sqlite3 *) baton->argv[0];
    // call c-function
    errcode = sqlite3_close_v2(db);
    JSBATON_ASSERT_OK();
  catch_error:
    (void) 0;
}

SQLMATH_API int dbDlopen(
    sqlite3_context * context,
    const char *filename,
    void **library
) {
// This function will set <library> = dlopen(<filename>).
    static const intptr_t isBusy = 1;
    for (int ii = 0; *library == (void *) isBusy && ii < 100; ii += 1) {
#if defined(_WIN32)
        Sleep(100);
#else
        usleep(100000);
#endif                          // _WIN32
    }
    if (*library == (void *) isBusy) {
        *library = (void *) 0;
        sqlite3_result_error2(context, "dbDlopen - dlopen(\"%s\") timeout",
            filename);
        return SQLITE_BUSY;
    }
    // intptr_t - a relational compare of unrelated pointers is undefined
    if ((intptr_t) * library > isBusy) {
        return 0;
    }
    *library = (void *) isBusy;
#if defined(_WIN32)
    *library = (void *) LoadLibrary(filename);
    if (*library == NULL) {
        sqlite3_result_error2(context,
            "dbDlopen - LoadLibrary(\"%s\") failed with code=%lu", filename,
            GetLastError());
        return SQLITE_ERROR;
    }
#else
    *library = dlopen(filename, RTLD_NOW | RTLD_GLOBAL);
    if (*library == NULL) {
        // fprintf(stderr, "%s", dlerror());
        sqlite3_result_error2(context, "dbDlopen - dlopen(\"%s\") - %s",
            filename, dlerror());
        return SQLITE_ERROR;
    }
#endif                          // _WIN32
    return 0;
}

// SQLMATH_API dbExec - start
typedef struct DbExecBindElem {
    const char *buf;
    char *key;
    int buflen;
    char datatype;
} DbExecBindElem;

static inline void dbExecStr99AppendValue(
    sqlite3_str * str99,
    sqlite3_stmt * pStmt,
    int ii
) {
// This function will append json-value to <str99> from <pStmt> at column <ii>.
    int64_t valInt64 = 0;
    switch (sqlite3_column_type(pStmt, ii)) {
    case SQLITE_INTEGER:
        valInt64 = sqlite3_column_int64(pStmt, ii);
        if (JS_MIN_SAFE_INTEGER <= valInt64
            // js-safe integer - emit as a json number
            && valInt64 <= JS_MAX_SAFE_INTEGER) {
            sqlite3_str_append(str99,
                (char *) sqlite3_column_text(pStmt, ii),
                sqlite3_column_bytes(pStmt, ii));
        } else {
            // convert integer to string
            str99JsonAppendText(str99,
                (char *) sqlite3_column_text(pStmt, ii),
                sqlite3_column_bytes(pStmt, ii));
        }
        break;
    case SQLITE_FLOAT:
        // r15 2026-12-18 [owner go]: %!.17g, was sqlite's %!.15g column
        // text - 62% of doubles came back off by <= 5e-15. Round-trips for
        // |x| ~1e-50..1e100 only: sqlite's decimal conversion errs beyond
        // (1e300 -> 9.999999999999999e+299, r16). Keep the isfinite arm:
        // without it inf prints 9.0e+999 and parses back as Infinity.
        sqlite3_str_appendf(str99,
            isfinite(sqlite3_column_double(pStmt, ii)) ? "%!.17g" : "null",
            sqlite3_column_double(pStmt, ii));
        break;
    case SQLITE_TEXT:
        // append text as json-escaped string
        str99JsonAppendText(str99,
            (char *) sqlite3_column_text(pStmt, ii),
            sqlite3_column_bytes(pStmt, ii));
        break;
        // case SQLITE_BLOB:
    default:                   /* case SQLITE_NULL: */
        sqlite3_str_append(str99, "null", 4);
        break;
    }
}

SQLMATH_API void dbExec(
    Jsbaton * baton
) {
// This function will run <zSql> in <db> and save any result (list of tables
// containing rows from SELECT/pragma/etc) as serialized json-string in <str99>.
    // declare var
    DbExecBindElem *bindElem = NULL;
    DbExecBindElem *bindList = NULL;
    const char *zBind = (char *) baton + JSBATON_OFFSET_ALL;
    const char *zSql = jsbatonGetString(baton, 1);
    const char *zTmp = NULL;
    int bindByKey = (int) baton->argv[3];
    int bindIdx = 0;
    int bindListLength = (int) baton->argv[2];
    int errcode = 0;
    int ii = 0;
    int jj = 0;
    int nCol = 0;
    int responseType = (int) baton->argv[4];
    sqlite3 *db = (sqlite3 *) baton->argv[0];
    sqlite3_stmt *pStmt = NULL; /* The current SQL statement */
    static const char bindPrefix[] = "$:@";
    // str99 - init
    STR99_ALLOCA(str99);
    // fprintf(stderr, "\nsqlmath._dbExec(db=%p blen=%d sql=%s)\n",
    //     db, bindListLength, zSql);
#if !defined(__EMSCRIPTEN__)
    // mutex enter
    sqlite3_mutex_enter(sqlite3_db_mutex(db));
#endif                          // __EMSCRIPTEN__
    if (zSql == NULL) {
        errcode = SQLITE_ERROR_ZSQL_NULL;
        JSBATON_ASSERT_OK();
    }
    // init bindList
    bindList =
        (DbExecBindElem *) sqlite3_malloc64(bindListLength *
        sizeof(DbExecBindElem));
    if (bindListLength > 0 && bindList == NULL) {
        errcode = SQLITE_NOMEM;
        JSBATON_ASSERT_OK();
    }
    bindElem = bindList;
    ii = 1;
    while (ii <= bindListLength) {
        // init key and
        if (bindByKey) {
            zBind += 1;
            bindElem->key = (char *) zBind + 4;
            zBind += 4 + *(int32_t *) zBind;
        }
        // init datatype
        bindElem->datatype = zBind[0];
        zBind += 1;
        switch (bindElem->datatype) {
        case SQLITE_DATATYPE_BLOB:
        case SQLITE_DATATYPE_TEXT:
            bindElem->buflen = *(int32_t *) zBind;
            bindElem->buf = zBind + 4;
            zBind += 4 + bindElem->buflen;
            break;
        case SQLITE_DATATYPE_EXTERNALBUFFER:
            bindElem->buflen = (int) baton->bufv[*(int32_t *) zBind].len;
            bindElem->buf = (char *) baton->bufv[*(int32_t *) zBind].buf;
            zBind += 4;
            break;
        case SQLITE_DATATYPE_FLOAT:
        case SQLITE_DATATYPE_INTEGER:
            bindElem->buf = zBind;
            zBind += 8;
            break;
        case SQLITE_DATATYPE_INTEGER_0:
        case SQLITE_DATATYPE_INTEGER_1:
        case SQLITE_DATATYPE_NULL:
        case SQLITE_DATATYPE_TEXT_0:
            break;
        default:
            errcode = SQLITE_ERROR_DATATYPE_INVALID;
            JSBATON_ASSERT_OK();
        }
        bindElem += 1;
        ii += 1;
    }
    // bracket database [
    if (responseType != SQLITE_RESPONSETYPE_LASTVALUE) {
        sqlite3_str_appendchar(str99, 1, '[');
    }
    // loop over each table - start
    while (1) {
        errcode = sqlite3_prepare_v2(db, zSql, -1, &pStmt, &zTmp);
        JSBATON_ASSERT_OK();
        // NULL exactly when only whitespace or comments remain
        // [r3 2026-12-18, was a whitespace skip plus a NUL test]
        if (pStmt == NULL) {
            break;
        }
        zSql = zTmp;
        // bind bindList to pStmt
        bindElem = bindList;
        ii = 1;
        while (ii <= bindListLength) {
            bindIdx = ii;
            jj = 0;
            while (jj < 3) {
                // if bindByKey, then get idx for given key
                if (bindByKey) {
                    bindElem->key[0] = bindPrefix[jj];
                    bindIdx =
                        sqlite3_bind_parameter_index(pStmt, bindElem->key);
                }
                if (bindIdx > 0) {
                    switch (bindElem->datatype) {
                    case SQLITE_DATATYPE_BLOB:
                    case SQLITE_DATATYPE_EXTERNALBUFFER:
                        errcode =
                            sqlite3_bind_blob(pStmt, bindIdx, bindElem->buf,
                            bindElem->buflen, SQLITE_STATIC);
                        break;
                    case SQLITE_DATATYPE_FLOAT:
                        errcode =
                            sqlite3_bind_double(pStmt, bindIdx,
                            *(double *) bindElem->buf);
                        break;
                    case SQLITE_DATATYPE_INTEGER:
                        errcode =
                            sqlite3_bind_int64(pStmt, bindIdx,
                            *(int64_t *) bindElem->buf);
                        break;
                    case SQLITE_DATATYPE_INTEGER_0:
                        errcode = sqlite3_bind_int(pStmt, bindIdx, 0);
                        break;
                    case SQLITE_DATATYPE_INTEGER_1:
                        errcode = sqlite3_bind_int(pStmt, bindIdx, 1);
                        break;
                    case SQLITE_DATATYPE_NULL:
                        errcode = sqlite3_bind_null(pStmt, bindIdx);
                        break;
                    case SQLITE_DATATYPE_TEXT_0:
                        errcode =
                            sqlite3_bind_text(pStmt, bindIdx, "", 0,
                            SQLITE_STATIC);
                        break;
                    case SQLITE_DATATYPE_TEXT:
                        errcode =
                            sqlite3_bind_text(pStmt, bindIdx, bindElem->buf,
                            bindElem->buflen, SQLITE_STATIC);
                        break;
                        // no default - the first bind loop rejected the rest
                    }
                    // ignore bind-range-error
                    if (errcode != SQLITE_RANGE) {
                        JSBATON_ASSERT_OK();
                    }
                }
                if (!bindByKey) {
                    break;
                }
                jj += 1;
            }
            bindElem += 1;
            ii += 1;
        }
        nCol = -1;
        // loop over each row - start
        while (1) {
            errcode = sqlite3_step(pStmt);
            if (errcode == SQLITE_DONE) {
                errcode = SQLITE_OK;
            }
            // if no next row, then break
            if (errcode != SQLITE_ROW) {
                // cleanup pStmt
                sqlite3_finalize(pStmt);
                pStmt = NULL;
                JSBATON_ASSERT_OK();
                break;
            }
            // switch (responseType) - start
            switch (responseType) {
            case SQLITE_RESPONSETYPE_LASTVALUE:
                // export last-value as json-value; nCol stays -1 here
                sqlite3_str_reset(str99);
                dbExecStr99AppendValue(str99, pStmt,
                    sqlite3_column_count(pStmt) - 1);
                break;
            default:
                // insert row of column-names
                if (nCol == -1) {
                    nCol = sqlite3_column_count(pStmt);
                    if (sqlite3_str_length(str99) > 1) {
                        sqlite3_str_append(str99, ",\n\n", 3);
                    }
                    // bracket table [, column [
                    sqlite3_str_append(str99, "[[", 2);
                    // loop over each column-name
                    ii = 0;
                    while (ii < nCol) {
                        if (ii > 0) {
                            sqlite3_str_appendchar(str99, 1, ',');
                        }
                        zTmp = sqlite3_column_name(pStmt, ii);
                        str99JsonAppendText(str99, zTmp,
                            (uint32_t) strlen(zTmp));
                        ii += 1;
                    }
                    // bracket column ]
                    sqlite3_str_appendchar(str99, 1, ']');
                }
                // bracket row [
                sqlite3_str_append(str99, ",\n[", 3);
                // loop over each column-value
                ii = 0;
                while (ii < nCol) {
                    if (ii > 0) {
                        sqlite3_str_appendchar(str99, 1, ',');
                    }
                    dbExecStr99AppendValue(str99, pStmt, ii);
                    ii += 1;
                }
                // bracket row ]
                sqlite3_str_appendchar(str99, 1, ']');
            }
            // switch (responseType) - end
        }
        // while (1)
        // loop over each row - end
        if (nCol != -1) {
            // bracket table ]
            sqlite3_str_appendchar(str99, 1, ']');
        }
    }
    // while (1)
    // loop over each table - end
    if (responseType != SQLITE_RESPONSETYPE_LASTVALUE) {
        // bracket database ]
        sqlite3_str_append(str99, "]\n", 2);
    }
    errcode = sqlite3_str_errcode(str99);
    JSBATON_ASSERT_OK();
    // copy str99 to baton
    baton->bufv[0].buf = (int64_t) str99->zText;
    baton->bufv[0].len = sqlite3_str_length(str99);
  catch_error:
    // cleanup pStmt
    sqlite3_finalize(pStmt);
    // cleanup bindList
    sqlite3_free(bindList);
    // cleanup str99
    if (errcode) {
        sqlite3_free(str99->zText);
    }
#if !defined(__EMSCRIPTEN__)
    // mutex leave
    sqlite3_mutex_leave(sqlite3_db_mutex(db));
#endif                          // __EMSCRIPTEN__
}

// SQLMATH_API dbExec - end

SQLMATH_API void dbFileLoad(
    Jsbaton * baton
) {
// This function will load/save <zFilename> to/from <db>.
/*
** https://www.sqlite.org/backup.html
** This function is used to load the contents of a database file on disk
** into the "main" database of open database connection pInMemory, or
** to save the current contents of the database opened by pInMemory into
** a database file on disk. pInMemory is probably an in-memory database,
** but this function will also work fine if it is not.
**
** Parameter zFilename points to a nul-terminated string containing the
** name of the database file on disk to load from or save to. If parameter
** isSave is non-zero, then the contents of the file zFilename are
** overwritten with the contents of the database opened by pInMemory. If
** parameter isSave is zero, then the contents of the database opened by
** pInMemory are replaced by data loaded from the file zFilename.
**
** An error code is reported through <baton> by JSBATON_ASSERT_OK().
*/
    sqlite3 *db = NULL;
    sqlite3 *pInMemory = (sqlite3 *) baton->argv[0];
    const char *zFilename = jsbatonGetString(baton, 1);
    const int isSave = (int) baton->argv[2];
    int errcode;                /* Function return code */
    sqlite3 *pFile;             /* Database connection opened on zFilename */
    sqlite3_backup *pBackup;    /* Backup object used to copy data */
    sqlite3 *pTo;               /* Database to copy to (pFile or pInMemory) */
    sqlite3 *pFrom;             /* Database to copy from (pFile or pInMemory) */
    /* Open the database file identified by zFilename. Exit early if this fails
     ** for any reason. */
    errcode = sqlite3_open(zFilename, &pFile);
    if (errcode == SQLITE_OK) {
        /* If this is a 'load' operation (isSave==0), then data is copied
         ** from the database file just opened to database pInMemory.
         ** Otherwise, if this is a 'save' operation (isSave==1), then data
         ** is copied from pInMemory to pFile.  Set the variables pFrom and
         ** pTo accordingly. */
        pFrom = (isSave ? pInMemory : pFile);
        pTo = (isSave ? pFile : pInMemory);
        /* Set up the backup procedure to copy from the "main" database of
         ** connection pFrom to the main database of connection pTo.
         ** If something goes wrong, pBackup will be set to NULL and an error
         ** code and message left in connection pTo.
         **
         ** If the backup object is successfully created, call backup_step()
         ** to copy data from pFile to pInMemory. Then call backup_finish()
         ** to release resources associated with the pBackup object.  If an
         ** error occurred, then an error code and message will be left in
         ** connection pTo. If no error occurred, then the error code belonging
         ** to pTo is set to SQLITE_OK.
         */
        pBackup = sqlite3_backup_init(pTo, "main", pFrom, "main");
        if (pBackup) {
            (void) sqlite3_backup_step(pBackup, -1);
            (void) sqlite3_backup_finish(pBackup);
        }
        errcode = sqlite3_errcode(pTo);
    }
    /* Close the database connection opened on database file zFilename. */
    (void) sqlite3_close(pFile);
    JSBATON_ASSERT_OK();
  catch_error:
    (void) 0;
}

SQLMATH_API void dbNoop(
    Jsbaton * baton
) {
// This function will do nothing.
    UNUSED_PARAMETER(baton);
}

SQLMATH_API void dbOpen(
    Jsbaton * baton
) {
// int sqlite3_open_v2(
//   const char *filename,   /* Database filename (UTF-8) */
//   sqlite3 **ppDb,         /* OUT: SQLite db handle */
//   int flags,              /* Flags */
//   const char *zVfs        /* Name of VFS module to use */
// );
    // declare var
    int errcode = 0;
    sqlite3 *db;
    const char *filename = jsbatonGetString(baton, 0);
    const int flags = (int) baton->argv[2];
    // call c-function
    errcode = sqlite3_open_v2(  //
        filename,               // filename
        &db,                    // db
        flags,                  // flags
        NULL);
    JSBATON_ASSERT_OK();
    // Per-connection, so every db and every pool-connection gets it.
    sqlite3_busy_timeout(db, (int) baton->argv[3]);
    // save db
    baton->argv[0] = (int64_t) db;
  catch_error:
    (void) 0;
}

// SQLMATH_API db - end

// SQLMATH_API doublewin - start
SQLMATH_API void doublewinAggfree(
    Doublewin ** dblwinAgg
) {
    if (dblwinAgg != NULL) {
        sqlite3_free(*dblwinAgg);
        *dblwinAgg = NULL;
    }
}

SQLMATH_API int doublewinAggmalloc(
    Doublewin ** dblwinAgg,
    const int nhead
) {
    // DOUBLEWIN_AGGREGATE_CONTEXT, the one caller, passes a non-NULL
    // dblwinAgg and nhead > 0
    if (*dblwinAgg) {
        return SQLITE_OK;
    }
    // nhead <= SQLITE_MAX_FUNCTION_ARG * WIN_SINEFIT_N, far below
    // SIZEOF_BLOB_MAX [r3 2026-12-18]
    const int alloc = sizeof(Doublewin) + nhead * sizeof(double) + 256;
    Doublewin *dblwin = sqlite3_malloc(alloc);
    if (dblwin == NULL) {
        return SQLITE_NOMEM;
    }
    // Zero dblwin after malloc.
    memset(dblwin, 0, alloc);
    dblwin->alloc = alloc;
    dblwin->nhead = nhead;
    *dblwinAgg = dblwin;
    return SQLITE_OK;
}

SQLMATH_API int doublewinAggpush(
    Doublewin ** dblwinAgg,
    const double xx
) {
    // every push follows a DOUBLEWIN_AGGREGATE_CONTEXT that returned on NULL
    Doublewin *dblwin = *dblwinAgg;
    // rotate wnn
    if (dblwin->wnn) {
        doublewinBody(dblwin)[(int) dblwin->waa] = xx;
        dblwin->waa += 1;
        if (dblwin->waa >= dblwin->nbody) {
            dblwin->waa = 0;
        }
        return SQLITE_OK;
    }
    const int nn =
        (int) (sizeof(Doublewin) / sizeof(double) + dblwin->nhead +
        dblwin->nbody);
    uint32_t alloc = (uint32_t) dblwin->alloc;
    if (nn * sizeof(double) >= alloc) {
        // error - toobig; at the cap a realloc cannot grow, so stop there
        if (SIZEOF_BLOB_MAX <= alloc) {
            doublewinAggfree(dblwinAgg);
            return SQLITE_NOMEM;
        }
        alloc = MATH_MIN(SIZEOF_BLOB_MAX, 2 * alloc);
        dblwin = sqlite3_realloc(dblwin, alloc);
        // error - nomem
        if (dblwin == NULL) {
            doublewinAggfree(dblwinAgg);
            return SQLITE_NOMEM;
        }
        // Zero dblwin after realloc.
        memset(                 //
            (char *) dblwin + (int) dblwin->alloc,      //
            0,                  //
            alloc - (int) dblwin->alloc);
        dblwin->alloc = alloc;
        *dblwinAgg = dblwin;
    }
    ((double *) dblwin)[nn] = xx;
    dblwin->nbody += 1;
    return SQLITE_OK;
}

SQLMATH_API double *doublewinBody(
    const Doublewin * dblwin
) {
    return (double *) ((char *) dblwin + sizeof(Doublewin)) +
        (int) dblwin->nhead;
}

SQLMATH_API double *doublewinHead(
    const Doublewin * dblwin
) {
    return (double *) ((char *) dblwin + sizeof(Doublewin));
}

// SQLMATH_API doublewin - end

// SQLMATH_API str99 - start
SQLMATH_API void str99ArrayAppendDouble(
    sqlite3_str * str99,
    const double xx
) {
// This function will append double <xx> to <str99>.
    sqlite3_str_append(str99, (char *) &xx, 8);
}

SQLMATH_API void str99ArrayAppendJsonarray(
    sqlite3_str * str99,
    const char *json,
    int nn
) {
// This function will append float-values from json-encoded-flat-array.
    // declare var
    int ii = 0;
    int jj = 0;
    // validate json
    for (; ii < nn; ii += 1) {
        if (json[ii] == '[') {
            break;
        }
    }
    for (; nn > ii; nn -= 1) {
        if (json[nn - 1] == ']') {
            break;
        }
    }
    if (nn <= ii) {
        goto catch_error_json;
    }
    jj = ii;
    // str99 - append double
    for (; ii < nn; ii += 1) {
        // skip whitespace
        switch (json[jj]) {
        case '[':
        case '\x09':
        case '\x0a':
        case '\x0d':
        case '\x20':
            jj = ii;
            break;
        default:
            switch (json[ii]) {
            case ',':
            case ']':
                str99ArrayAppendDouble(str99, atof(json + jj));
                jj = ii + 1;
                break;
            }
            break;
        }
        switch (json[jj]) {
        case ',':
            goto catch_error_json;
        case ']':
            if (sqlite3_str_length(str99) > 0) {
                goto catch_error_json;
            }
            break;
        }
    }
    return;
  catch_error_json:
    sqlite3_str_reset(str99);
    str99->accError = SQLITE_ERROR_JSON_ARRAY_INVALID;
}

SQLMATH_API void str99ResultBlob(
    sqlite3_str * str99,
    sqlite3_context * context
) {
// This function will return <str99> as result-blob in given <context>.
    sqlite3_result_blob(context, (char *) sqlite3_str_value(str99),
        sqlite3_str_length(str99),
        // destructor
        sqlite3_free);
}

SQLMATH_API void str99ResultText(
    sqlite3_str * str99,
    sqlite3_context * context
) {
// This function will return <str99> as result-text in given <context>.
    sqlite3_result_text(context, (char *) sqlite3_str_value(str99),
        sqlite3_str_length(str99),
        // destructor
        sqlite3_free);
}

// SQLMATH_API str99 - end

SQLMATH_API int doubleSign(
    const double aa
) {
// This function will return sign of <aa>.
    return aa < 0 ? -1 : aa > 0 ? 1 : 0;
}

SQLMATH_API void doublearrayResult(
    sqlite3_context * context,
    const double *arr,
    const int nn,
    void (*xDel) (void *)       // NOLINT
) {
// This function will return double *<arr> as binary-double-array
// in given <context>.
    sqlite3_result_blob(context, arr, nn * sizeof(double), xDel);
}

SQLMATH_API int jsbatonAssertOk(
    Jsbaton * baton,
    sqlite3 * db,
    int errcode
) {
// This function will assert <errcode> == SQLITE_OK.
    if (errcode == 0) {
        return 0;
    }
    // r1 2026-12-18: "%s" - sqlite's message may hold a '%'
    jsbatonSetErrmsg(baton, "%s", (     //
            errcode == SQLITE_ERROR_DATATYPE_INVALID    //
            ? "sqlmath._dbExec - invalid datatype"      //
            : errcode == SQLITE_ERROR_ZSQL_NULL //
            ? "sqlmath._dbExec - cannot execute null sql-string"        //
            : db == NULL || sqlite3_errcode(db) == SQLITE_OK    //
            ? sqlite3_errstr(errcode)   //
            : sqlite3_errmsg(db)));
    return errcode;
}

SQLMATH_API char *jsbatonGetErrmsg(
    Jsbaton * baton
) {
// This function will return <baton>->errmsg.
    return baton->errmsg;
}

SQLMATH_API char *jsbatonGetString(
    Jsbaton * baton,
    int argi
) {
// This function will return string-value from <baton> at <argi>.
    if (baton->argv[argi] == 0) {
        return NULL;
    }
    return (char *) baton + ((size_t) baton->argv[argi] + 1 + 4);
}

SQLMATH_API void jsbatonSetErrmsg(
    Jsbaton * baton,
    const char *format,
    ...
) {
// This function will set <baton>->errmsg.
    if (baton == NULL) {
        return;
    }
    char *buf = jsbatonGetErrmsg(baton);
    if (buf[0] != '\x00') {
        return;
    }
    va_list argptr;
    va_start(argptr, format);
    vsnprintf(buf, SIZEOF_ERRMSG, format, argptr);
    va_end(argptr);
    // an empty message would read as success [squash review 2026-12-19]
    if (buf[0] == '\x00') {
        buf[0] = '?';
    }
}

SQLMATH_API void jsonResultDoublearray(
    sqlite3_context * context,
    const double *arr,
    int nn
) {
// This function will return double *<arr> as json-result-text
// in given <context>.
    STR99_ALLOCA(str99);
    sqlite3_str_appendchar(str99, 1, '[');
    for (int ii = 0; ii < nn; ii += 1) {
        sqlite3_str_appendf(str99, isfinite(arr[ii]) ? "%s%!.15g" : "%snull",
            ii ? "," : "", arr[ii]);
    }
    sqlite3_str_appendchar(str99, 1, ']');
    const int errcode = sqlite3_str_errcode(str99);
    if (errcode) {
        sqlite3_str_reset(str99);
        sqlite3_result_error_code(context, errcode);
        return;
    }
    str99ResultText(str99, context);
}

SQLMATH_API void sqlite3_result_double_or_null(
    sqlite3_context * context,
    const double xx
) {
// This function will result sqlite-NULL if <xx> is not finite (NaN or
// +/-Infinity), else result <xx> as sqlite-REAL.
    if (isfinite(xx)) {
        sqlite3_result_double(context, xx);
        return;
    }
    sqlite3_result_null(context);
}

SQLMATH_API void sqlite3_result_error2(
    sqlite3_context * context,
    const char *format,
    ...                         // NOLINT
) {
// This function will return formatted error-message as sqlite-result.
    // r1 2026-12-18: not static - napi worker threads share it
    char errbuf[256] = { 0 };
    va_list argptr;
    va_start(argptr, format);
    // sqlite's - prints a NULL %s as "", libc's is undefined [r6]
    sqlite3_vsnprintf(sizeof(errbuf), errbuf, format, argptr);
    va_end(argptr);
    sqlite3_result_error(context, errbuf, -1);
}

SQLMATH_API double sqlite3_value_double_or_nan(
    sqlite3_value * arg
) {
// This function will return NAN if NULL else double.
    return sqlite3_value_type(arg) ==
        SQLITE_NULL ? NAN : sqlite3_value_double(arg);
}

SQLMATH_API double sqlite3_value_double_or_prev(
    sqlite3_value * arg,
    double *previous
) {
// This function will save <arg> as <previous> if not NULL.
    if (sqlite3_value_type(arg) != SQLITE_NULL) {
        *previous = sqlite3_value_double(arg);
    }
    return *previous;
}


// file sqlmath_base - SQLMATH_FUNC
SQLMATH_FUNC static void sql1_castrealornull_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will cast <argv>[0] to double or null.
    UNUSED_PARAMETER(argc);
    sqlite3_result_double(context, sqlite3_value_double_or_nan(argv[0]));
}

SQLMATH_FUNC static void sql1_castrealorzero_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will cast <argv>[0] to double or zero.
    UNUSED_PARAMETER(argc);
    const double xx = sqlite3_value_double(argv[0]);
    sqlite3_result_double(context, isfinite(xx) ? xx : 0);
}

SQLMATH_FUNC static void sql1_casttextorempty_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will cast <argv>[0] to text or empty-string.
    UNUSED_PARAMETER(argc);
    switch (sqlite3_value_type(argv[0])) {
        // case SQLITE_BLOB:
        // case SQLITE_FLOAT:
        // case SQLITE_INTEGER:
    case SQLITE_NULL:
        sqlite3_result_text(context, "", 0, SQLITE_STATIC);
        return;
    case SQLITE_TEXT:
        sqlite3_result_value(context, argv[0]);
        return;
    }
    sqlite3_result_text(context, (char *) sqlite3_value_text(argv[0]),
        // -1: to NUL; TRANSIENT: value_text dies on return
        -1, SQLITE_TRANSIENT);
}

SQLMATH_FUNC static void sql1_copyblob_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will copy blob/text/value <argv>[0].
    UNUSED_PARAMETER(argc);
    sqlite3_result_value(context, argv[0]);
}

SQLMATH_FUNC static void sql1_doublearray_extract_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will extract double-value <xx> from <argv>[0]
// at position <argv>[ii]. If <xx> is not finite, then return NULL.
    UNUSED_PARAMETER(argc);
    const int ii = sqlite3_value_int(argv[1]);
    // blob before bytes - a zeroblob that fails to expand on oom then
    // reads 0 bytes, not N over a NULL pointer [r5 2026-12-18]
    const double *arr = sqlite3_value_blob(argv[0]);
    const int nn = sqlite3_value_bytes(argv[0]) / sizeof(double);
    if (0 <= ii && ii < nn) {
        const double xx = arr[ii];
        if (isfinite(xx)) {
            sqlite3_result_double(context, xx);
            return;
        }
    }
}

SQLMATH_FUNC static void sql1_doublearray_jsonfrom_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will return binary-double-array from json-encoded-flat-array.
    UNUSED_PARAMETER(argc);
    // declare var
    int errcode = 0;
    // str99 - to-array
    STR99_ALLOCA(str99);
    str99ArrayAppendJsonarray(  //
        str99,                  // array
        // text, not blob - NUL-terminated, so a trailing ']' reads no further
        (char *) sqlite3_value_text(argv[0]),   // json
        sqlite3_value_bytes(argv[0]));  // nn
    STR99_RESULT_ERROR(str99);
    // str99 - result
    str99ResultBlob(str99, context);
  catch_error:
    (void) 0;
}

SQLMATH_FUNC static void sql1_doublearray_jsonto_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will return json-encoded-flat-array from binary-double-array.
    UNUSED_PARAMETER(argc);
    jsonResultDoublearray(context,
        (double *) sqlite3_value_blob(argv[0]),
        sqlite3_value_bytes(argv[0]) / sizeof(double));
}

// SQLMATH_FUNC sql1_gzip_xxx_func - start

SQLMATH_FUNC static void sql1_gzip_compress_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will gzip-compress <argv[0]> using zlib's deflate-algorithm.
    UNUSED_PARAMETER(argc);
    // declare var
    z_stream strm = { 0 };
    int errcode = Z_OK;
    uint8_t *gzip_buf = NULL;
    // init argv
    const uint8_t *src_buf = sqlite3_value_blob(argv[0]);
    if (src_buf == NULL) {
        sqlite3_result_error(context,   //
            "gzip_compress - Input cannot be NULL", -1);
        return;
    }
    const int src_len = sqlite3_value_bytes(argv[0]);
    if (SIZEOF_BLOB_MAX < src_len) {
        goto catch_error;
    }
    // uLong compressBound(
    //     uLong sourceLen
    // );
    const int gzip_len = (int) compressBound(src_len) + 18;
    gzip_buf = sqlite3_malloc(gzip_len);
    if (!gzip_buf) {
        goto catch_error;
    }
    // int deflateInit2(
    //     z_streamp strm,
    //     int level,
    //     int method,
    //     int windowBits,
    //     int memLevel,
    //     int strategy
    // );
    errcode = deflateInit2(     //
        &strm,                  //
        Z_DEFAULT_COMPRESSION,  //
        Z_DEFLATED,             //
        15 + 16,                //
        8,                      //
        Z_DEFAULT_STRATEGY);
    if (errcode != Z_OK) {
        goto catch_error;
    }
    strm.avail_in = (uLong) src_len;
    strm.next_in = (uint8_t *) src_buf;
    strm.avail_out = (uLong) gzip_len;
    strm.next_out = gzip_buf;
    // int deflate(
    //     z_streamp strm,
    //     int flush
    // );
    errcode = deflate(&strm, Z_FINISH);
    if (errcode != Z_STREAM_END) {
        sqlite3_result_error2(context,  //
            "gzip_compress - deflate() failed - %d", errcode);
        goto cleanup;
    }
    sqlite3_result_blob(context, gzip_buf, gzip_len - (int) strm.avail_out,
        sqlite3_free);
    deflateEnd(&strm);
    return;
  catch_error:
    sqlite3_result_error_nomem(context);
  cleanup:
    // int deflateEnd(
    //     z_streamp strm
    // );
    deflateEnd(&strm);
    sqlite3_free(gzip_buf);
}

SQLMATH_FUNC static void sql1_gzip_uncompress_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will gzip-uncompress <argv[0]> using zlib's inflate-algorithm.
    UNUSED_PARAMETER(argc);
    // declare var
    z_stream strm = { 0 };
    uint8_t *src_buf = NULL;
    int src_len = 4096;
    int errcode = Z_OK;
    // init argv
    const uint8_t *gzip_buf = sqlite3_value_blob(argv[0]);
    if (gzip_buf == NULL) {
        sqlite3_result_error(context,   //
            "gzip_uncompress - Input cannot be NULL", -1);
        return;
    }
    const int gzip_len = sqlite3_value_bytes(argv[0]);
    if (SIZEOF_BLOB_MAX < gzip_len) {
        sqlite3_result_error_nomem(context);
        return;
    }
    // int inflateInit2(
    //     z_streamp strm,
    //     int windowBits
    // );
    errcode = inflateInit2(&strm, 15 + 16);
    if (errcode != Z_OK) {
        goto catch_error;
    }
    strm.avail_in = (uLong) gzip_len;
    strm.next_in = (uint8_t *) gzip_buf;
    // Allocate the initial output buffer
    src_buf = sqlite3_malloc(src_len);
    if (!src_buf) {
        goto catch_error;
    }
    do {
        // Set up the output buffer for the next decompression step.
        // `total_out` is the total bytes decompressed so far.
        strm.avail_out = (uLong) src_len - strm.total_out;
        strm.next_out = src_buf + strm.total_out;
        errcode = inflate(&strm, Z_NO_FLUSH);
        if (errcode < 0) {
            sqlite3_result_error2(context,      //
                "gzip_uncompress - inflate() failed - %d", errcode);
            goto cleanup;
        }
        // If the output buffer is full, reallocate to double its capacity.
        if (strm.avail_out == 0 && errcode != Z_STREAM_END) {
            src_len = src_len * 2;
            if (SIZEOF_BLOB_MAX < src_len) {    // Check for overflow
                goto catch_error;
            }
            uint8_t *src_tmp = sqlite3_realloc(src_buf, src_len);
            if (!src_tmp) {
                goto catch_error;
            }
            src_buf = src_tmp;
        }
    } while (errcode != Z_STREAM_END);
    sqlite3_result_blob(context, src_buf, (int) strm.total_out, sqlite3_free);
    inflateEnd(&strm);
    return;
  catch_error:
    sqlite3_result_error_nomem(context);
  cleanup:
    // int inflateEnd(
    //     z_streamp strm
    // );
    inflateEnd(&strm);
    sqlite3_free(src_buf);
}

// SQLMATH_FUNC sql1_gzip_xxx_func - end

SQLMATH_FUNC static void sql1_idatefromto_func0(
/*
**    datetime( TIMESTRING, MOD, MOD, ...)
**
** Return int64 YYYYMMDDHHMMSS
*/
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv,
    int typeFrom,
    int typeTo
) {
    // r1 2026-12-18: only idateto passes -1, as typeTo; check argc first,
    // so a call with no date argument cannot read past argv
    if (argc < 1 + (typeTo == -1)) {
        sqlite3_result_error(context,
            "idate - wrong number of arguments", -1);
        return;
    }
    // shift typeTo from argv
    if (typeTo == -1) {
        const char *zType = (char *) sqlite3_value_text(argv[0]);
        argc -= 1;
        argv += 1;
        if (sqlite3_stricmp(zType, "IDATE") == 0) {
            typeTo = IDATE_TYPE_IDATE;
        } else if (sqlite3_stricmp(zType, "IEPOCH") == 0) {
            typeTo = IDATE_TYPE_IEPOCH;
        } else if (sqlite3_stricmp(zType, "IJULIAN") == 0) {
            typeTo = IDATE_TYPE_IJULIAN;
        } else if (sqlite3_stricmp(zType, "ITEXT") == 0) {
            typeTo = IDATE_TYPE_ITEXT;
        } else if (sqlite3_stricmp(zType, "ITEXTYMD") == 0) {
            typeTo = IDATE_TYPE_ITEXTYMD;
        } else if (sqlite3_stricmp(zType, "IY") == 0) {
            typeTo = IDATE_TYPE_IY;
        } else if (sqlite3_stricmp(zType, "IYM") == 0) {
            typeTo = IDATE_TYPE_IYM;
        } else if (sqlite3_stricmp(zType, "IYMD") == 0) {
            typeTo = IDATE_TYPE_IYMD;
        } else if (sqlite3_stricmp(zType, "IYMDH") == 0) {
            typeTo = IDATE_TYPE_IYMDH;
        } else if (sqlite3_stricmp(zType, "IYMDHM") == 0) {
            typeTo = IDATE_TYPE_IYMDHM;
        } else if (sqlite3_stricmp(zType, "IYMDHMS") == 0) {
            typeTo = IDATE_TYPE_IYMDHMS;
        }
        if (typeTo == -1) {
            sqlite3_result_error2(context,      //
                "idateto - invalid 1st argument typeTo='%s'", zType);
            return;
        }
    }
    // parse argv[0]
    DateTime __dt = { 0 };
    DateTime *dt = &__dt;
    int modeYmd = 0;
    if (typeFrom == IDATE_TYPE_IDATE) {
        const sqlite3_int64 idate64 = sqlite3_value_int64(argv[0]);
        modeYmd = 10000101 <= idate64 && idate64 <= 99991231;
        // parse yyyymmdd
        {
            const int yyyymmdd =
                (int) (modeYmd ? idate64 : idate64 / 1000000);
            dt->validYMD = 1;
            dt->Y = yyyymmdd / 10000;
            dt->M = (yyyymmdd / 100) % 100;
            dt->D = yyyymmdd % 100;
        }
        // parse hhmmss
        if (!modeYmd) {
            const int hhmmss = idate64 % 1000000;
            dt->validHMS = 1;
            dt->h = hhmmss / 10000;
            dt->m = (hhmmss / 100) % 100;
            dt->s = hhmmss % 100;
        }
        // validate dt
        // idate64 bound - a huge one wraps the (int) yyyymmdd cast
        if (!((0 <= idate64 && idate64 <= 99991231235959)
                && (1000 <= dt->Y && dt->Y <= 9999)
                && (1 <= dt->M && dt->M <= 12)
                && (1 <= dt->D && dt->D <= 31)
                && (0 <= dt->h && dt->h < 24)
                && (0 <= dt->m && dt->m < 60)
                && (0 <= dt->s && dt->s < 60))) {
            return;
        }
    }
    if (sqlite3_isDate2(context, argc, argv, dt, typeFrom)) {
        return;
    }
    // serialize result
    switch (typeTo) {
    case IDATE_TYPE_IEPOCH:
        sqlite3_result_int64(context,
            dt->iJD / 1000 - 21086676 * (int64_t) 10000);
        return;
    case IDATE_TYPE_IJULIAN:
        sqlite3_result_double(context, dt->iJD / 86400000.0);
        return;
    case IDATE_TYPE_ITEXT:
        {
            char zBuf[10 + 1 + 8 + 1] = { 0 };
            sqlite3_snprintf(sizeof(zBuf), zBuf,        //
                "%04d-%02d-%02d %02d:%02d:%02d",        //
                dt->Y, dt->M, dt->D, dt->h, dt->m, (int) dt->s);
            sqlite3_result_text(context, zBuf, sizeof(zBuf) - 1,
                SQLITE_TRANSIENT);
        }
        return;
    case IDATE_TYPE_ITEXTYMD:
        {
            char zBuf[10 + 1] = { 0 };
            sqlite3_snprintf(sizeof(zBuf), zBuf,        //
                "%04d-%02d-%02d",       //
                dt->Y, dt->M, dt->D);
            sqlite3_result_text(context, zBuf, sizeof(zBuf) - 1,
                SQLITE_TRANSIENT);
        }
        return;
    case IDATE_TYPE_IY:
        dt->M = 0;
        dt->D = 0;
        modeYmd = 1;
        break;
    case IDATE_TYPE_IYM:
        dt->D = 0;
        modeYmd = 1;
        break;
    case IDATE_TYPE_IYMD:
        modeYmd = 1;
        break;
    case IDATE_TYPE_IYMDH:
        dt->m = 0;
        dt->s = 0;
        modeYmd = 0;
        break;
    case IDATE_TYPE_IYMDHM:
        dt->s = 0;
        modeYmd = 0;
        break;
    case IDATE_TYPE_IYMDHMS:
        modeYmd = 0;
        break;
        // case IDATE_TYPE_IDATE:
    }
    if (modeYmd) {
        sqlite3_result_int(context, dt->Y * 10000 + dt->M * 100 + dt->D);
        return;
    }
    sqlite3_result_int64(context,       //
        (int64_t) (dt->Y * 10000 + dt->M * 100 + dt->D) * 1000000       //
        + (int64_t) (dt->h * 10000 + dt->m * 100 + (int) dt->s));
}

SQLMATH_FUNC static void SQL1_IDATE_FUNC(
    idateadd,
    IDATE_TYPE_IDATE,
    IDATE_TYPE_IDATE
);

SQLMATH_FUNC static void SQL1_IDATE_FUNC(
    idatefrom,
    IDATE_TYPE_IDEFAULT,
    IDATE_TYPE_IYMDHMS
);

SQLMATH_FUNC static void SQL1_IDATE_FUNC(
    idatefromepoch,
    IDATE_TYPE_IEPOCH,
    IDATE_TYPE_IYMDHMS
);

SQLMATH_FUNC static void SQL1_IDATE_FUNC(
    idateto,
    IDATE_TYPE_IDATE,
    -1
);

SQLMATH_FUNC static void SQL1_IDATE_FUNC(
    idatetoepoch,
    IDATE_TYPE_IDATE,
    IDATE_TYPE_IEPOCH
);

SQLMATH_FUNC static void SQL1_IDATE_FUNC(
    idateymdfrom,
    IDATE_TYPE_IDEFAULT,
    IDATE_TYPE_IYMD
);

SQLMATH_FUNC static void SQL1_IDATE_FUNC(
    idateymdfromepoch,
    IDATE_TYPE_IEPOCH,
    IDATE_TYPE_IYMD
);

// SQLMATH_FUNC sql1_lgbm_xxx_func - start
// https://lightgbm.readthedocs.io/en/latest/C-API.html
SQLMATH_FUNC static void sql1_lgbm_dlopen_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will init lgbm.
    UNUSED_PARAMETER(argc);
    const char *filename = (char *) sqlite3_value_text(argv[0]);
    int errcode = dbDlopen(context, filename, (void **) &lgbm_library);
    if (errcode) {
        sqlite3_result_error_code(context, errcode);
        return;
    }
    LGBM_dlsym();
}

SQLMATH_FUNC static void sql1_lgbm_trainfromdataset_func0(
    sqlite3_context * context,
    // argv - train
    const char *param_train,
    const int num_iteration,
    const int eval_step,
    // argv - data
    const DatasetHandle train_data
) {
// This function will create-and-train <model_str> from training data.
    // booster - init
    BoosterHandle booster = NULL;
    char *model_str = NULL;
    int errcode = 0;
    // no LGBM_ASSERT_DLOPEN - the one caller already called LGBM_ functions
    errcode = LGBM_BoosterCreate(       //
        train_data,             // const DatasetHandle train_data,
        param_train,            // const char *param_train,
        &booster);              // BoosterHandle *out
    LGBM_ASSERT_OK();
    // booster - train
    char *eval_names[LGBM_EVAL_OUT_LEN_MAX] = { 0 };
    char eval_buf[LGBM_EVAL_OUT_LEN_MAX * LGBM_EVAL_BUF_LEN_MAX] = { 0 };
    double eval_results[LGBM_EVAL_OUT_LEN_MAX] = { 0 };
    int eval_len = 0;
    int is_finished = 0;
    size_t eval_name_len = 0;
    for (int ii = 0; ii < LGBM_EVAL_OUT_LEN_MAX; ii += 1) {
        eval_names[ii] = &eval_buf[ii * LGBM_EVAL_BUF_LEN_MAX];
    }
    errcode = LGBM_BoosterGetEvalCounts(booster, &eval_len);
    LGBM_ASSERT_OK();
    if (eval_len > LGBM_EVAL_OUT_LEN_MAX) {
        sqlite3_result_error2(context,
            "lgbm_trainfromdataset - number-of-metrics must be <= %d",
            LGBM_EVAL_OUT_LEN_MAX);
        goto catch_error;
    }
    errcode = LGBM_BoosterGetEvalNames( //
        booster,                // BoosterHandle handle,
        LGBM_EVAL_OUT_LEN_MAX,  // const int len,
        &eval_len,              // int *out_len,
        LGBM_EVAL_BUF_LEN_MAX,  // const size_t buffer_len,
        &eval_name_len,         // size_t *out_buffer_len,
        (char **) eval_names);  // char **out_strs
    LGBM_ASSERT_OK();
    for (int ii = 0; ii < num_iteration; ii += 1) {
        errcode = LGBM_BoosterUpdateOneIter(booster, &is_finished);
        LGBM_ASSERT_OK();
        // GetEval scores the training set; only the print reads it [r9]
        if (eval_step > 0 && (ii + 1) % eval_step == 0) {
            errcode = LGBM_BoosterGetEval(      //
                booster,        // BoosterHandle handle,
                0,              // int data_idx,
                &eval_len,      // int *out_len,
                eval_results);  // double *out_results
            LGBM_ASSERT_OK();
            fprintf(stderr, "    lgbm_trainfromdataset - round %d -", ii + 1);
            for (int jj = 0; jj < eval_len; jj += 1) {
                fprintf(stderr, " %s=%.6f", eval_names[jj], eval_results[jj]);
            }
            fprintf(stderr, "\n");
        }
    }
    // booster - save
    int64_t model_len = 0;
    errcode = LGBM_BoosterSaveModelToString(    //
        booster,                // BoosterHandle handle,
        0,                      // int start_iteration,
        -1,                     // int num_iteration,
        // C_API_FEATURE_IMPORTANCE_SPLIT, // int feature_importance_type,
        C_API_FEATURE_IMPORTANCE_GAIN,  // int feature_importance_type,
        0,                      // int64_t buffer_len,
        &model_len,             // int64_t *out_len,
        model_str);             // char *out_str
    LGBM_ASSERT_OK();
    model_str = sqlite3_malloc64(model_len);
    if (model_str == NULL) {
        sqlite3_result_error_nomem(context);
        goto catch_error;
    }
    errcode = LGBM_BoosterSaveModelToString(    //
        booster,                // BoosterHandle handle,
        0,                      // int start_iteration,
        -1,                     // int num_iteration,
        // C_API_FEATURE_IMPORTANCE_SPLIT, // int feature_importance_type,
        C_API_FEATURE_IMPORTANCE_GAIN,  // int feature_importance_type,
        model_len,              // int64_t buffer_len,
        &model_len,             // int64_t *out_len,
        model_str);             // char *out_str
    LGBM_ASSERT_OK();
    sqlite3_result_blob64(context, model_str, model_len, sqlite3_free);
    // sqlite owns it now
    model_str = NULL;
  catch_error:
    LGBM_BoosterFree(booster);
    sqlite3_free(model_str);
}

// SQLMATH_FUNC sql1_lgbm_xxx_func - end

SQLMATH_FUNC static void sql1_random1_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will generate high-quality random-float between 0 <= xx < 1.
    UNUSED_PARAMETER(argc);
    UNUSED_PARAMETER(argv);
    uint64_t ii = 0;
    sqlite3_randomness(sizeof(ii), &ii);
    sqlite3_result_double(context,
        ((double) ii) / ((double) UINT64_MAX) * (1.0 - DBL_EPSILON));
}

SQLMATH_FUNC static void sql1_roundorzero_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will round <argv>[0] to decimal <argv>[1].
    UNUSED_PARAMETER(argc);
    if (sqlite3_value_numeric_type(argv[0]) == SQLITE_NULL) {
        sqlite3_result_double(context, 0);
        return;
    }
    // declare var
    char *zBuf = NULL;
    double rr = sqlite3_value_double(argv[0]);
    int nn = sqlite3_value_int(argv[1]);
    nn = MATH_MIN(nn, 30);
    nn = MATH_MAX(nn, 0);
    // If YY==0 and XX will fit in a 64-bit int,
    // handle the rounding directly,
    // otherwise use printf.
    if (rr < -4503599627370496.0 || rr > +4503599627370496.0) {
    } else if (nn == 0) {
        // The value has no fractional part so there is nothing to round
        rr = (double) ((sqlite_int64) (rr + (rr < 0 ? -0.5 : +0.5)));
    } else {
        zBuf = sqlite3_mprintf("%.*f", nn, rr);
        if (zBuf == NULL) {
            sqlite3_result_error_nomem(context);
            return;
        }
        rr = strtod(zBuf, NULL);
        // cleanup sqlite3_mprintf()
        sqlite3_free(zBuf);
    }
    sqlite3_result_double(context, rr);
}

SQLMATH_FUNC static void sql1_squared_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
/*
** Implementation of the squared() function
** the argument is an integer.
** Since SQLite isn't strongly typed (almost untyped actually) this is a bit pedantic
*/
    UNUSED_PARAMETER(argc);
    switch (sqlite3_value_numeric_type(argv[0])) {
    case SQLITE_INTEGER:
    case SQLITE_FLOAT:
        {
            double rVal = sqlite3_value_double(argv[0]);
            sqlite3_result_double(context, rVal * rVal);
        }
        return;
    }
}

SQLMATH_FUNC static void sql1_throwerror_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will return sqlite3_result_error_code(argv[0]).
    UNUSED_PARAMETER(argc);
    // declare var
    int errcode = sqlite3_value_int(argv[0]);
    if (0 <= errcode && errcode <= 28) {
        sqlite3_result_error_code(context, errcode);
        return;
    }
    sqlite3_result_error_code(context, SQLITE_INTERNAL);
}

// SQLMATH_FUNC sql2_columntype_func - start
typedef struct AggColumntype {
    int columntype;
} AggColumntype;

SQLMATH_FUNC static void sql2_columntype_final(
    sqlite3_context * context
) {
// This function will return columntype for given <column>.
    // agg - init
    SQLITE3_AGGREGATE_CONTEXT(AggColumntype);
    // agg - null-case
    if (agg->columntype == 0) {
        agg->columntype = SQLITE_INTEGER;
    }
    sqlite3_result_int(context, agg->columntype);
}

SQLMATH_FUNC static void sql2_columntype_step(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will return columntype for given <column>.
    UNUSED_PARAMETER(argc);
    // agg - init
    SQLITE3_AGGREGATE_CONTEXT(AggColumntype);
    // agg - null-case
    if (agg->columntype == 0) {
        agg->columntype = SQLITE_INTEGER;
    }
    switch (sqlite3_value_type(argv[0])) {
    case SQLITE_BLOB:
        agg->columntype = SQLITE_BLOB;
        break;
    case SQLITE_FLOAT:
        if (agg->columntype == SQLITE_INTEGER
            || agg->columntype == SQLITE_COLUMNTYPE_INTEGER_BIG) {
            agg->columntype = SQLITE_FLOAT;
        }
        break;
    case SQLITE_INTEGER:
        {
            const int64_t val = sqlite3_value_int64(argv[0]);
            // r1 2026-12-18: was unconditional, so one big int turned a
            // float or text column into INTEGER_BIG
            if (agg->columntype == SQLITE_INTEGER
                && !(-0x80000000LL <= val && val <= 0x7fffffffLL)) {
                agg->columntype = SQLITE_COLUMNTYPE_INTEGER_BIG;
            }
        }
        break;
        // case SQLITE_NULL:
    case SQLITE_TEXT:
        if (agg->columntype == SQLITE_INTEGER
            || agg->columntype == SQLITE_COLUMNTYPE_INTEGER_BIG
            || agg->columntype == SQLITE_FLOAT) {
            agg->columntype = SQLITE_TEXT;
        }
        if (agg->columntype == SQLITE_TEXT
            && sqlite3_value_bytes(argv[0]) > 255) {
            agg->columntype = SQLITE_COLUMNTYPE_TEXT_BIG;
        }
        break;
    }
}

// SQLMATH_FUNC sql2_columntype_func - end

// SQLMATH_FUNC sql2_lgbm_trainfromtable_func - start
typedef struct AggLgbmDataset {
    char param_data[LGBM_PARAM_BUF_LEN_MAX];
    //
    char param_train[LGBM_PARAM_BUF_LEN_MAX];
    int num_iteration;
    int eval_step;
} AggLgbmDataset;

SQLMATH_FUNC static void sql2_lgbm_trainfromtable_final(
    sqlite3_context * context
) {
// This function will aggregate sql-table into lgbm-dataset.
    float *label = NULL;
    // dblwin - init
    DOUBLEWIN_AGGREGATE_CONTEXT(0);
    // dblwin - null-case
    if (dblwin->nbody == 0) {
        goto catch_error;
    }
    AggLgbmDataset *agg = (AggLgbmDataset *) dblwin_head;
    // label - init
    DatasetHandle out = NULL;
    const int ncol = (int) dblwin->ncol;
    const int nrow = (int) dblwin->nbody / ncol;
    int errcode = 0;
    label = sqlite3_malloc(nrow * sizeof(float));
    if (label == NULL) {
        sqlite3_result_error_nomem(context);
        goto catch_error;
    }
    int kk = 0;
    int ll = 0;
    for (int ii = 0; ii < nrow; ii += 1) {
        label[ii] = (float) dblwin_body[kk];
        kk += 1;
        for (int jj = 1; jj < ncol; jj += 1) {
            dblwin_body[ll] = dblwin_body[kk];
            kk += 1;
            ll += 1;
        }
    }
    // dataset - init
    errcode = LGBM_DatasetCreateFromMat(        //
        dblwin_body,            // const void *data,
        C_API_DTYPE_FLOAT64,    // int data_type,
        (int32_t) nrow,         // int32_t nrow,
        (int32_t) ncol - 1,     // int32_t ncol,
        1,                      // int is_row_major,
        agg->param_data,        // const char *param_data,
        NULL,                   // const DatasetHandle reference,
        &out);                  // DatasetHandle *out
    LGBM_ASSERT_OK();
    errcode = LGBM_DatasetSetField(     //
        out,                    // DatasetHandle handle,
        "label\x00",            // const char *field_name,
        label,                  // const void *field_data,
        nrow,                   // int num_element,
        C_API_DTYPE_FLOAT32);   // int type
    LGBM_ASSERT_OK();
    // agg - train
    sql1_lgbm_trainfromdataset_func0(context,   //
        // argv - train
        agg->param_train,       // param_train
        agg->num_iteration,     // num_iteration
        agg->eval_step,         // eval_step
        // argv - data
        out);                   // train_data
    LGBM_DatasetFree(out);
  catch_error:
    doublewinAggfree(dblwinAgg);
    sqlite3_free(label);
}

SQLMATH_FUNC static void sql2_lgbm_trainfromtable_step(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will aggregate sql-table into lgbm-dataset.
    const int argc_train = 3;
    const int argc0 = argc_train + 2;
    const int ncol = argc - argc0;
    if (ncol < 1) {
        sqlite3_result_error(context,
            "lgbm_trainfromtable - wrong number of arguments", -1);
        return;
    }
    // Asserted here, before a row is stored, so _final leaves by nbody == 0.
    LGBM_ASSERT_DLOPEN();
    DOUBLEWIN_AGGREGATE_CONTEXT(sizeof(AggLgbmDataset) / sizeof(double) + 1);
    if (dblwin->nbody == 0) {
        // dblwin - init ncol
        dblwin->ncol = ncol;
        // agg - init
        AggLgbmDataset *agg = (AggLgbmDataset *) dblwin_head;
        int param_bytes = sqlite3_value_bytes(argv[argc_train + 0]);
        if (param_bytes + 1 >= LGBM_PARAM_BUF_LEN_MAX) {
            sqlite3_result_error2(context,
                "lgbm_trainfromtable"
                " - param_data must be < %d bytes",
                LGBM_PARAM_BUF_LEN_MAX - 1);
            return;
        }
        // snprintf - a NULL %s gives "", and the bound is checked above
        sqlite3_snprintf(LGBM_PARAM_BUF_LEN_MAX, agg->param_data, "%s",
            sqlite3_value_text(argv[argc_train + 0]));
        // argv[argc_train + 1], reference, is ignored - r1 2026-12-18: no sql
        // func makes a dataset handle, so any non-NULL was a wild pointer
        param_bytes = sqlite3_value_bytes(argv[0]);
        if (param_bytes + 1 >= LGBM_PARAM_BUF_LEN_MAX) {
            sqlite3_result_error2(context,
                "lgbm_trainfromtable"
                " - param_train must be < %d bytes",
                LGBM_PARAM_BUF_LEN_MAX - 1);
            return;
        }
        sqlite3_snprintf(LGBM_PARAM_BUF_LEN_MAX, agg->param_train, "%s",
            sqlite3_value_text(argv[0]));
        agg->num_iteration = sqlite3_value_int(argv[1]);
        agg->eval_step = sqlite3_value_int(argv[2]);
    }
    // dblwin - push xx
    for (int ii = 0; ii < ncol; ii += 1) {
        DOUBLEWIN_AGGREGATE_PUSH(sqlite3_value_double_or_nan(argv[argc0 +
                    ii]));
    }
}

// SQLMATH_FUNC sql2_lgbm_trainfromtable_func - end

// SQLMATH_FUNC sql3_lgbm_predictfortable_func - start
typedef struct AggLgbmPredict {
    BoosterHandle booster;      // booster
    int num_iteration;          // [out] Number of iterations of this booster
    //
    FastConfigHandle fastConfig;        // [out] FastConfig object
    int64_t nnn;                // number of elements
    double result[256];         // [out] Pointer to array with predictions
} AggLgbmPredict;

SQLMATH_FUNC static void sql3_lgbm_predictfortable_value(
    sqlite3_context * context
) {
// This function will make prediction for sql-table from <model_str>.
    // agg - init
    SQLITE3_AGGREGATE_CONTEXT(AggLgbmPredict);
    // agg - null-case
    if (agg->nnn <= 0) {
        return;
    }
    sqlite3_result_blob(context, (char *) agg->result,
        (int) agg->nnn * sizeof(double), SQLITE_TRANSIENT);
}

SQLMATH_FUNC static void sql3_lgbm_predictfortable_final(
    sqlite3_context * context
) {
// This function will make prediction for sql-table from <model_str>.
    int errcode = 0;
    // agg - value
    sql3_lgbm_predictfortable_value(context);
    // agg - init
    SQLITE3_AGGREGATE_CONTEXT(AggLgbmPredict);
    // agg - cleanup
    LGBM_ASSERT_DLOPEN();
    // fastConfig first - a failing BoosterFree jumps past what follows
    errcode = LGBM_FastConfigFree(agg->fastConfig);
    LGBM_ASSERT_OK();
    errcode = LGBM_BoosterFree(agg->booster);
    LGBM_ASSERT_OK();
  catch_error:
    (void) 0;
}

SQLMATH_FUNC static void sql3_lgbm_predictfortable_inverse(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will make prediction for sql-table from <model_str>.
    UNUSED_PARAMETER(argc);
    UNUSED_PARAMETER(argv);
    UNUSED_PARAMETER(context);
}

static void sql3_lgbm_predictfortable_step(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will make prediction for sql-table from <model_str>.
    const int argc0 = 5;
    const int ncol = argc - argc0;
    int errcode = 0;
    if (ncol < 1) {
        sqlite3_result_error(context,
            "lgbm_predictfortable - wrong number of arguments", -1);
        return;
    }
    // agg - init
    SQLITE3_AGGREGATE_CONTEXT(AggLgbmPredict);
    if (agg->nnn == 0) {
        const char *model_str = (char *) sqlite3_value_text(argv[0]);
        // lightgbm builds a std::string from param_pred, so NULL is UB
        if (model_str == NULL || sqlite3_value_text(argv[4]) == NULL) {
            sqlite3_result_error(context,
                "lgbm_predictfortable - model_str and param_pred"
                " cannot be NULL", -1);
            return;
        }
        LGBM_ASSERT_DLOPEN();
        errcode = LGBM_BoosterLoadModelFromString(      //
            model_str,          // const char *model_str,
            &agg->num_iteration,        // int *out_num_iteration,
            &agg->booster);     // BoosterHandle *out
        LGBM_ASSERT_OK();
        errcode = LGBM_BoosterPredictForMatSingleRowFastInit(   //
            agg->booster,       // BoosterHandle handle,
            // argv[1] ignored - r1 2026-12-18: result[] holds normal output;
            // contrib output would overrun it
            C_API_PREDICT_NORMAL,       // const int predict_type,
            sqlite3_value_int(argv[2]), // const int start_iteration,
            sqlite3_value_int(argv[3]), // const int num_iteration,
            C_API_DTYPE_FLOAT64,        // const int data_type,
            ncol,               // const int32_t ncol,
            // const char *parameter,
            (char *) sqlite3_value_text(argv[4]),       //
            &agg->fastConfig);  // FastConfigHandle *out_fastConfig
        LGBM_ASSERT_OK();
    }
    double data[SQLITE_MAX_FUNCTION_ARG] = { 0 };
    for (int ii = 0; ii < ncol; ii += 1) {
        data[ii] = sqlite3_value_double_or_nan(argv[argc0 + ii]);
    }
    errcode = LGBM_BoosterPredictForMatSingleRowFast(   //
        agg->fastConfig,        // FastConfigHandle fastConfig_handle,
        data,                   // const void *data,
        &agg->nnn,              // int64_t *out_len,
        agg->result);           // double *out_result
    LGBM_ASSERT_OK();
    // fprintf(stderr, "    lgbm_predictfortable - out_len=%I64d\n", agg->nnn);
  catch_error:
    (void) 0;
}

// SQLMATH_FUNC sql3_lgbm_predictfortable_func - end

// SQLMATH_FUNC sql2_stdev_func - start
// r2 2026-12-18: aggregate only - no caller uses it as a window, and its
// inverse lost a removal when the next step's value was NULL.
typedef struct AggStdev {
    double mxx;                 // x-mean
    double nnn;                 // number of elements
    double vxx;                 // x-M2 (sum of squared deviations from mxx)
} AggStdev;

SQLMATH_FUNC static void sql2_stdev_final(
    sqlite3_context * context
) {
// This function will aggregate elements and calculate sample-stdev.
    // agg - init
    SQLITE3_AGGREGATE_CONTEXT(AggStdev);
    // agg - null-case
    if (agg->nnn <= 0) {
        return;
    }
    sqlite3_result_double(context,
        agg->nnn == 1 ? 0 : sqrt(agg->vxx / (agg->nnn - 1)));
}

static void sql2_stdev_step(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will aggregate elements and calculate sample-stdev.
    UNUSED_PARAMETER(argc);
    // agg - init
    SQLITE3_AGGREGATE_CONTEXT(AggStdev);
    // agg - welford - increment agg->vxx
    if (sqlite3_value_numeric_type(argv[0]) != SQLITE_NULL) {
        const double xx = sqlite3_value_double(argv[0]);
        const double dx = xx - agg->mxx;
        agg->nnn += 1;
        agg->mxx += dx / agg->nnn;
        agg->vxx += dx * (xx - agg->mxx);
    }
}

// SQLMATH_FUNC sql2_stdev_func - end

// SQLMATH_FUNC sql3_win_coinflip2_func - start
// FOLLOWING-FRAME [measured 2026-11-10]: correct on shrinking frames,
// because inverse decrements the counts that value reads.
// INPUT ENCODING - each column takes ONE value, whose SIGN alone drives
// nflip, nhead, nstreak, ntail, outcome exactly as it always has.
// nhithead, nhittail and key 'biasba50' need a SECOND bit per row - was
// the flip called CORRECTLY - so they read a 4-state code the caller
// builds as SIGN(outcome) * (1 + hit):
//     +2 head-hit  +1 head-miss  0 excluded  -1 tail-miss  -2 tail-hit
// Sign stays the OUTCOME class, so nhead and ntail ARE the two class
// denominators balanced-accuracy divides by.
// A column fed a RAW value (a price return, say) still yields correct
// nflip, nhead, nstreak, ntail, outcome - but its nhithead, nhittail and
// biasba50 are MEANINGLESS, the magnitude carrying no hit-bit. Do not
// read those three off such a column.
typedef struct WinCoinflip {
    double nflip;               // number of coin-flips
    double nhead;               // number of coin-flips landing on head
    double nhithead;            // number of head-flips called correctly
    double nhittail;            // number of tail-flips called correctly
    double nstreak;             // current head/tail win-streak
    double ntail;               // number of coin-flips landing on tail
    double outcome;             // current-outcome - head=+1, tail=-1, tie=0
} WinCoinflip;
static const int WIN_COINFLIP_N = sizeof(WinCoinflip) / sizeof(double);

SQLMATH_FUNC static void sql3_win_coinflip2_value(
    sqlite3_context * context
) {
// This function will aggregate bias of given coin-flips landing on head,
// ranging from -0.5 (never head) to 0.0 (no bias) to 0.5 (always head).
    // dblwin - init
    DOUBLEWIN_AGGREGATE_CONTEXT(0);
    // dblwin - result
    doublearrayResult(context, dblwin_head, (int) dblwin->nhead,
        SQLITE_TRANSIENT);
}

SQLMATH_FUNC static void sql3_win_coinflip2_final(
    sqlite3_context * context
) {
// This function will aggregate bias of given coin-flips landing on head,
// ranging from -0.5 (never head) to 0.0 (no bias) to 0.5 (always head).
    // dblwin - value
    sql3_win_coinflip2_value(context);
    // dblwin - init
    DOUBLEWIN_AGGREGATE_CONTEXT(0);
    // dblwin - cleanup
    doublewinAggfree(dblwinAgg);
}

SQLMATH_FUNC static void sql3_win_coinflip2_inverse(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will aggregate bias of given coin-flips landing on head,
// ranging from -0.5 (never head) to 0.0 (no bias) to 0.5 (always head).
    // dblwin - init
    const int ncol = argc;
    DOUBLEWIN_AGGREGATE_CONTEXT(0);
    // dblwin - inverse
    WinCoinflip *agg = (WinCoinflip *) dblwin_head;
    for (int ii = 0; ii < ncol; ii += 1) {
        const double val = sqlite3_value_double(argv[0]);
        const int outcome = doubleSign(val);
        const int hit = fabs(val) > 1.5;
        const int sstreak = doubleSign(agg->nstreak);
        agg->nflip -= 1;
        agg->nhead -= outcome == +1;
        agg->nhithead -= hit && outcome == +1;
        agg->nhittail -= hit && outcome == -1;
        agg->nstreak = sstreak * fmin(sstreak * agg->nstreak, agg->nflip);
        agg->ntail -= outcome == -1;
        // increment counter
        agg += 1;
        argv += 1;
    }
}

SQLMATH_FUNC static void sql3_win_coinflip2_step(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will aggregate bias of given coin-flips landing on head,
// ranging from -0.5 (never head) to 0.0 (no bias) to 0.5 (always head).
    if (argc < 1) {
        sqlite3_result_error(context,
            "win_coinflip2 - wrong number of arguments", -1);
        return;
    }
    // dblwin - init
    const int ncol = argc;
    DOUBLEWIN_AGGREGATE_CONTEXT(ncol * WIN_COINFLIP_N);
    // dblwin - calculate coin-flip-bias
    WinCoinflip *agg = (WinCoinflip *) dblwin_head;
    for (int ii = 0; ii < ncol; ii += 1) {
        const double val = sqlite3_value_double(argv[0]);
        const int outcome = doubleSign(val);
        const int hit = fabs(val) > 1.5;
        const int sstreak = doubleSign(agg->nstreak);
        agg->nflip += 1;
        agg->nhead += outcome == +1;
        agg->nhithead += hit && outcome == +1;
        agg->nhittail += hit && outcome == -1;
        agg->nstreak = outcome == sstreak ? agg->nstreak + outcome : outcome;
        agg->ntail += outcome == -1;
        agg->outcome = outcome;
        // increment counter
        agg += 1;
        argv += 1;
    }
}

SQLMATH_FUNC static void sql1_coinflip_extract_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will extract <val> from WinCoinflip-object, with given <key>.
    UNUSED_PARAMETER(argc);
    // validate argv
    const int icol = sqlite3_value_int(argv[1]);
    // blob before bytes, as in doublearray_extract
    const WinCoinflip *blob0 = sqlite3_value_blob(argv[0]);
    const uint32_t bytes = (uint32_t) sqlite3_value_bytes(argv[0]);
    if (icol < 0) {
        sqlite3_result_error(context,
            "coinflip_extract - 2nd argument must be integer column >= 0",
            -1);
        return;
    }
    // (size_t) - an int product wraps on a huge icol [r3 2026-12-18]
    if (bytes < ((size_t) icol + 1) * WIN_COINFLIP_N * sizeof(double)) {
        sqlite3_result_error(context,
            "coinflip_extract"
            " - 1st argument as coinflip-object does not have enough columns",
            -1);
        return;
    }
    const WinCoinflip *agg = blob0 + icol;
    const char *key = (char *) sqlite3_value_text(argv[2]);
    if (key == NULL) {
        sqlite3_result_error(context,
            "coinflip_extract - 3rd argument 'key' must not be NULL", -1);
        return;
    }
    const char *keyList[] = {
        "nflip",
        "nhead",
        "nhithead",
        "nhittail",
        "nstreak",
        "ntail",
        "outcome"
    };
    for (int ii = 0; ii < WIN_COINFLIP_N; ii += 1) {
        if (strcmp(key, keyList[ii]) == 0) {
            sqlite3_result_int(context, (int) (((double *) agg)[ii]));
            return;
        }
    }
    // balanced-accuracy less the 0.5 a zero-skill caller scores - the
    // MEAN of the head-hit-rate and the tail-hit-rate, so each class
    // weighs the same however lopsided the panel is. Reads the 4-state
    // input code documented at WinCoinflip; NULL until BOTH classes are
    // non-empty, 0.0/0.0 being NaN and result_double_or_null mapping
    // that to NULL. Fraction like every bias* key, NOT points - the 50
    // names the pts convention, it is not the scale.
    if (strcmp(key, "biasba50") == 0) {
        sqlite3_result_double_or_null(context, (        //
                0.5 * (         //
                    agg->nhithead / agg->nhead +        //
                    agg->nhittail / agg->ntail) -       //
                0.5));          //
        return;
    }
    // bias for head
    if (strcmp(key, "biashead") == 0) {
        sqlite3_result_double_or_null(context, agg->nhead / agg->nflip - 0.5);
        return;
    }
    sqlite3_result_error(context,
        "coinflip_extract - 3rd argument is invalid key", -1);
}

// SQLMATH_FUNC sql3_win_coinflip2_func - end

// SQLMATH_FUNC sql3_win_quantile2_func - start
// FOLLOWING-FRAME LIMIT [measured 2026-11-10, deferred]: inverse only
// flags the oldest value for the next step to replace, so a frame ending
// "k FOLLOWING" (k > 0) returns a stale result on its last k rows.
// Correct on frames ending at CURRENT ROW - all betadog uses.
SQLMATH_FUNC static void sql3_win_quantile2_inverse(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will calculate running quantile.
    UNUSED_PARAMETER(argv);
    // dblwin - init
    DOUBLEWIN_AGGREGATE_CONTEXT(0);
    dblwin->wnn = 1;
    // dblwin - inverse
    const int ncol = argc / 2;
    const int nstep = ncol * 2;
    const int nn = (int) dblwin->nbody - nstep;
    double *arr = dblwin_body + 1;
    double *xxa = dblwin_body + 0 + (int) dblwin->waa;
    for (int ii = 0; ii < ncol; ii += 1) {
        const double xx = *xxa;
        int jj = 0;
        for (; jj < nn && arr[jj] < xx; jj += nstep) {
        }
        for (; jj < nn; jj += nstep) {
            arr[jj] = arr[jj + nstep];
        }
        arr[jj] = INFINITY;
        arr += 2;
        xxa += 2;
    }
}

SQLMATH_FUNC static void sql3_win_quantile2_step(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will calculate running quantile.
    if (argc < 2 || argc % 2) {
        sqlite3_result_error(context,
            "win_quantile2 - wrong number of arguments", -1);
        return;
    }
    // dblwin - init
    const int ncol = argc / 2;
    DOUBLEWIN_AGGREGATE_CONTEXT(2 * ncol);
    // dblwin - push xx
    for (int ii = 0; ii < ncol; ii += 1) {
        sqlite3_value_double_or_prev(argv[ii * 2 + 1], &dblwin_head[ii]);
        DOUBLEWIN_AGGREGATE_PUSH(dblwin_head[ii]);
        DOUBLEWIN_AGGREGATE_PUSH(       //
            dblwin->wnn ? dblwin_body[(int) dblwin->waa] : INFINITY);
    }
    // dblwin - calculate quantile
    const int nstep = ncol * 2;
    const int nn = (int) dblwin->nbody / nstep;
    double *arr = dblwin_body + 1;
    for (int ii = 0; ii < ncol; ii += 1) {
        // init argQuantile
        double argQuantile = sqlite3_value_double_or_nan(argv[2 * ii + 0]);
        if (!(0 <= argQuantile && argQuantile <= 1)) {
            sqlite3_result_error(context,
                "win_quantile2"
                " - argument 'quantile' must be between 0 and 1 inclusive",
                -1);
            return;
        }
        argQuantile *= (nn - 1);
        const int kk1 = (int) floor(argQuantile) * nstep;
        const int kk2 = kk1 + nstep;
        argQuantile = fmod(argQuantile, 1);
        // calculate quantile
        const double xx = dblwin_head[ii];
        int jj = (nn - 2) * nstep;
        for (; jj >= 0 && arr[jj] > xx; jj -= nstep) {
            arr[jj + nstep] = arr[jj];
        }
        arr[jj + nstep] = xx;
        dblwin_head[ncol + ii] = argQuantile == 0       //
            ? arr[kk1]          //
            : (1 - argQuantile) * arr[kk1] + argQuantile * arr[kk2];
        arr += 2;
    }
}

SQLMATH_FUNC static void sql3_win_quantile2_value(
    sqlite3_context * context
) {
// This function will calculate running quantile.
    // dblwin - init
    DOUBLEWIN_AGGREGATE_CONTEXT(0);
    // nhead = 2 * ncol, set at alloc; 0 on an empty frame [r18]
    if (!dblwin->nhead) {
        return;
    }
    // dblwin - result
    doublearrayResult(context, dblwin_head + (int) dblwin->nhead / 2,
        (int) dblwin->nhead / 2, SQLITE_TRANSIENT);
}

SQLMATH_FUNC static void sql3_win_quantile2_final(
    sqlite3_context * context
) {
// This function will calculate running quantile.
    // dblwin - value
    sql3_win_quantile2_value(context);
    // dblwin - init
    DOUBLEWIN_AGGREGATE_CONTEXT(0);
    // dblwin - cleanup
    doublewinAggfree(dblwinAgg);
}

// SQLMATH_FUNC sql3_win_quantile2_func - end

// SQLMATH_FUNC sql3_win_sinefit2_func - start
// FOLLOWING-FRAME LIMIT [measured 2026-11-10, deferred]: inverse only
// flags the oldest value for the next step to replace, so a frame ending
// "k FOLLOWING" (k > 0) returns a stale result on its last k rows.
// Correct on frames ending at CURRENT ROW - all betadog uses.
#define WIN_SINEFIT_WSF_XX(ii) (xxyy[ii + 0])
#define WIN_SINEFIT_WSF_YY(ii) (xxyy[ii + 1])
// residual against the CURRENT window line - laa, lbb in scope [r15]
#define WIN_SINEFIT_WSF_RC(ii) \
    (WIN_SINEFIT_WSF_YY(ii) - laa - lbb * WIN_SINEFIT_WSF_XX(ii))

typedef struct WinSinefit {
    double laa;                 // linest y-intercept
    double lbb;                 // linest slope
    //
    double mxx;                 // x-mean
    double myy;                 // y-mean
    double nnn;                 // number of elements
    //
    double rrb;                 // r-current
    //
    double saa;                 // sine amplitude
    double see;                 // sine y-stdev
    double spp;                 // sine phase
    double sww;                 // sine angular-frequency
    //
    double vxx;                 // x-M2 (sum of squared deviations from mxx)
    double vxy;                 // xy-C2 (sum of cross deviations)
    double vyy;                 // y-M2 (sum of squared deviations from myy)
    //
    double wbb;                 // window-position-right
    double wnn;                 // window-mode
    //
    double xxa;                 // x-left (outgoing window value)
    double xxb;                 // x-current
    double xxr;                 // x-refit
    double yya;                 // y-left (outgoing window value)
    double yyb;                 // y-current
} WinSinefit;
static const int WIN_SINEFIT_N = sizeof(WinSinefit) / sizeof(double);
// r16 2026-12-18 [owner go]: 2, was 3 - the stored insertion-time residual
// and its mrr, vrr, rra went dead once the sine fit current-line residuals.
static const int WIN_SINEFIT_STEP = 2;

static void winSinefitLnr(
    WinSinefit * wsf
) {
// This function will calculate running simple-linear-regression as:
//     yy = laa + lbb*xx
    const double invn0 = 1.0 / wsf->nnn;
    const double xx = wsf->xxb;
    const double yy = wsf->yyb;
    double mxx = wsf->mxx;
    double myy = wsf->myy;
    double vxx = wsf->vxx;
    double vxy = wsf->vxy;
    double vyy = wsf->vyy;
    // calculate lnr - myy, vyy
    if (wsf->wnn) {
        // calculate running lnr - window
        // NOTE: vxx/vyy/vxy are updated using deviations from the OLD
        // (pre-update) mxx/myy rather than the raw xx/xxa/yy/yya values.
        // This is algebraically identical to the original
        // "(xx*xx - xxa*xxa) - dx*(dx*invn0 + 2*mxx)" form -- expand
        // (xx-mxx)^2 - (xxa-mxx)^2 = (xx*xx - xxa*xxa) - 2*mxx*dx to see
        // the two are equal -- but avoids catastrophic cancellation from
        // squaring large raw values (e.g. unix-epoch xx) before
        // differencing.
        const double xxa = wsf->xxa;
        const double yya = wsf->yya;
        const double dx = xx - xxa;
        const double dy = yy - yya;
        const double dxb = xx - mxx;    // deviation of incoming point
        const double dxa = xxa - mxx;   // deviation of outgoing point
        const double dyb = yy - myy;
        const double dya = yya - myy;
        vxx += dxb * dxb - dxa * dxa - dx * dx * invn0;
        // r25 2026-12-18: clamp - one off-level point leaving a frozen window
        // left vyy -5e-16 until resync, so mee read NULL, not 0.
        vyy = fmax(0, vyy + dyb * dyb - dya * dya - dy * dy * invn0);
        vxy += dxb * dyb - dxa * dya - dx * dy * invn0;
        mxx += dx * invn0;
        myy += dy * invn0;
    } else {
        // calculate running lnr - welford
        const double dx = xx - mxx;
        const double dy = yy - myy;
        // welford - increment vxx
        mxx += dx * invn0;
        vxx += dx * (xx - mxx);
        // welford - increment vyy
        myy += dy * invn0;
        vyy += dy * (yy - myy);
        // welford - increment vxy
        vxy += dy * (xx - mxx);
    }
    // calculate lnr - laa, lbb, rr
    const double lbb = vxy / vxx;
    const double laa = myy - lbb * mxx;
    double rr = yy - (laa + lbb * xx);
    rr = isfinite(rr) ? rr : 0;
    // wsf - save
    wsf->laa = laa;
    wsf->lbb = lbb;
    wsf->mxx = mxx;
    wsf->myy = myy;
    wsf->rrb = rr;
    wsf->vxx = vxx;
    wsf->vxy = vxy;
    wsf->vyy = vyy;
}

static void winSinefitLnrFull(
    WinSinefit * wsf,
    const double *xxyy,
    const int nbody,
    const int ncol
) {
// This function will recompute mxx, myy, vxx, vyy, vxy from
// scratch off the full window-buffer <xxyy>. The incremental swap-update
// in winSinefitLnr() (subtracting the outgoing point, adding the incoming
// one) accumulates floating-point error over long streams because it
// repeatedly differences near-equal magnitudes. This function is O(window
// size) instead of O(1), so call it periodically (e.g. once per full
// window-rotation, see caller) rather than on every step.
    // the one caller runs after an inverse, so nnn >= 1
    const double invn0 = 1.0 / wsf->nnn;
    // r24 2026-12-18 [owner standing go]: mean as an offset from the first
    // point - a frozen y then gives myy exact, vyy = vxy = 0, lxy NULL; the
    // plain sum/n was off ~3e-13 and drove |lxy| to 3.4 on flat input.
    const double xx0 = WIN_SINEFIT_WSF_XX(0);
    const double yy0 = WIN_SINEFIT_WSF_YY(0);
    double sxx = 0;
    double syy = 0;
    for (int ii = 0; ii < nbody; ii += ncol * WIN_SINEFIT_STEP) {
        sxx += WIN_SINEFIT_WSF_XX(ii) - xx0;
        syy += WIN_SINEFIT_WSF_YY(ii) - yy0;
    }
    const double mxx = xx0 + sxx * invn0;
    const double myy = yy0 + syy * invn0;
    double vxx = 0;
    double vyy = 0;
    double vxy = 0;
    for (int ii = 0; ii < nbody; ii += ncol * WIN_SINEFIT_STEP) {
        const double dx = WIN_SINEFIT_WSF_XX(ii) - mxx;
        const double dy = WIN_SINEFIT_WSF_YY(ii) - myy;
        vxx += dx * dx;
        vyy += dy * dy;
        vxy += dx * dy;
    }
    // wsf - save (population sum-of-deviations, matching existing convention
    // that vxx/vyy/vxy are NOT divided by nnn)
    wsf->mxx = mxx;
    wsf->myy = myy;
    wsf->vxx = vxx;
    wsf->vyy = vyy;
    wsf->vxy = vxy;
}

static double winSinefitSppPick(
    const double *xxyy,
    const int nbody,
    const int ncol,
    const double laa,
    const double lbb,
    const double saa,
    const double sww,
    double *sppOut
) {
// This function will offset <sppOut> by pi if root of derivative is maxima
// instead of minima, and return the raw sum of squared residuals of the phase
// kept - the quantity gauss-newton minimises; the sine has no intercept, so a
// centered sum would credit a free 6th parameter.
// r1 2026-12-18: was two byte-identical blocks in winSinefitSnr.
// r13 2026-12-18 [owner go]: was a welford update with a fixed 1/nnn step, an
// EMA-centered sum that is neither raw nor centered; on 6,279 prod
// a_ml_train_i fits the raw pick moved 24 phases (9 by pi), see +8.9% mean.
    const double spp = *sppOut;
    double tmp = 0;
    const double spp2 = fmod(spp + MATH_PI, 2 * MATH_PI);
    double rr = 0;
    double vrr1 = 0;            // sum of squared residuals, phase spp
    double vrr2 = 0;            // sum of squared residuals, phase spp2
    for (int ii = 0; ii < nbody; ii += ncol * WIN_SINEFIT_STEP) {
        tmp = fmod(sww * WIN_SINEFIT_WSF_XX(ii), 2 * MATH_PI);
        rr = WIN_SINEFIT_WSF_RC(ii) - saa * sin(tmp + spp);
        vrr1 += rr * rr;
        rr = WIN_SINEFIT_WSF_RC(ii) - saa * sin(tmp + spp2);
        vrr2 += rr * rr;
    }
    if (vrr2 < vrr1) {
        *sppOut = spp2;
        return vrr2;
    }
    return vrr1;
}

static void winSinefitSnr(
    WinSinefit * wsf,
    double *xxyy,
    const int nbody,
    const int ncol
) {
// This function will calculate running sine-regression as:
//     yy = saa*sin(sww*xx + spp)
    // declare var0
    const double nnn = nbody / (ncol * WIN_SINEFIT_STEP);
    const double invn0 = 1.0 / nnn;
    // r15 2026-12-18 [owner go]: the sine fits yy - (current line), via
    // WIN_SINEFIT_WSF_RC; it fitted the stored per-point rr column (cut
    // r16), each point's residual against the line at its arrival (corr
    // 0.70 median to the current one, sd 1.18x).
    const double laa = wsf->laa;
    const double lbb = wsf->lbb;
    double inva = 0;
    double saa = 0;
    double spp = 0;
    double sww = 0;
    double tmp = 0;
    // guess snr - saa
    saa = sqrt(2 * wsf->vyy * invn0     //
        * (1 - wsf->vxy * wsf->vxy / (wsf->vxx * wsf->vyy)));
    inva = 1.0 / saa;
    // sqrt never returns a negative, so !isnormal covers saa <= 0
    if (!isnormal(saa) || wsf->vxx <= 0 || !isnormal(wsf->vxx)) {
        goto catch_nan;
    }
    // guess snr - sww - using x-M2 (sum of squared deviations from mxx)
    // window-period
    sww = 2 * MATH_PI / sqrt(4.0 * wsf->vxx * invn0);
    // guess snr - spp - using multivariate-linear-regression
    if (1) {
        double sumxx = 0;
        double sumxy = 0;
        double sumxz = 0;
        double sumyy = 0;
        double sumyz = 0;
        // szz  ~ sin(sww*tt + spp)
        // szz  ~ sbb*sxx + scc*syy
        // sbb  = sin(spp)
        // scc  = cos(spp)
        // sxx  = cos(sww*tt)
        // syy  = sin(sww*tt)
        // rr   = szz - sbb*sxx - scc*syy
        // gb   = d/db[z-b*x-c*y]^2 = -2*x*(z - b*x - c*y)
        // gc   = d/dc[z-b*x-c*y]^2 = -2*y*(z - b*x - c*y)
        // invp = 1/(sum(xx)*sum(yy) - sum(xy)^2)
        // sbb  = invp*(sum(yy)*sum(xz) - sum(xy)*sum(yz))
        // scc  = invp*(sum(xx)*sum(yz) - sum(xy)*sum(xz))
        // spp  = asin(sbb) = acos(scc)
        // spp  = atan2(sbb, scc)
        for (int ii = 0; ii < nbody; ii += ncol * WIN_SINEFIT_STEP) {
            tmp = sww * WIN_SINEFIT_WSF_XX(ii);
            const double sxx = cos(tmp);
            const double syy = sin(tmp);
            // Use de-trended residual.
            const double szz = inva * WIN_SINEFIT_WSF_RC(ii);
            sumxx += sxx * sxx;
            sumxy += sxx * syy;
            sumxz += sxx * szz;
            sumyy += syy * syy;
            sumyz += syy * szz;
        }
        const double sbb = sumyy * sumxz - sumxy * sumyz;
        const double scc = sumxx * sumyz - sumxy * sumxz;
        spp = atan2(sbb, scc);
        if (!isfinite(spp)) {
            spp = 0;
        }
    }
    // Offset spp by pi if root of derivative is maxima instead of minima.
    winSinefitSppPick(xxyy, nbody, ncol, laa, lbb, saa, sww, &spp);
    // calculate snr - spp, sww - using gauss-newton-method
    for (int jj = 16; jj > 0; jj -= 1) {
        double gp = 0;          // gradient-phase
        double gw = 0;          // gradient-frequency
        double hpp = 0;         // hessian ddr/dpdp
        double hpw = 0;         // hessian ddr/dpdw
        double hww = 0;         // hessian ddr/dwdw
        // yy   ~ saa*sin(sww*tt + spp)
        // cost = cos(sww*tt + spp)
        // sint = sin(sww*tt + spp)
        // sxx  = sint*sint
        // sxy  = sint*yy
        // saa  = sxy/sxx
        //
        // yy   ~ saa*sin(sww*tt + spp)
        // cost = cos(sww*tt + spp)
        // sint = sin(sww*tt + spp)
        // rr   = yy/saa - sint
        // gp   =     d/dp[y-sin(w*t+p)]^2 = 2*(        0 - cost*rr)
        // gw   =     d/dw[y-sin(w*t+p)]^2 = 2*(        0 - cost*rr)*tt
        // hpp  = d^2/dpdp[y-sin(w*t+p)]^2 = 2*(cost*cost + sint*rr)
        // hpw  = d^2/dpdw[y-sin(w*t+p)]^2 = 2*(cost*cost + sint*rr)*tt
        // hww  = d^2/dwdw[y-sin(w*t+p)]^2 = 2*(cost*cost + sint*rr)*tt*tt
        for (int ii = 0; ii < nbody; ii += ncol * WIN_SINEFIT_STEP) {
            const double tt = WIN_SINEFIT_WSF_XX(ii);
            tmp = fmod(sww * tt, 2 * MATH_PI) + spp;
            const double cost = cos(tmp);
            const double sint = sin(tmp);
            // solve spp, sww
            const double rr = inva * WIN_SINEFIT_WSF_RC(ii) - sint;
            tmp = -cost * rr;
            gp += tmp;
            gw += tmp * tt;
            tmp = cost * cost;
            // tmp = cost * cost + sint * rr;
            hpp += tmp;
            hpw += tmp * tt;
            hww += tmp * tt * tt;
        }
        // [hpp hpw][dp] = [gp]
        // [hpw hww][dw] = [gw]
        // [dp] = 1 /    [ hww -hpw][gp]
        // [dw] =  / det [-hpw  hpp][gw]
        // det  = hpp*hww - hpw*hpw
        // dp   = 1/det*( hww*gp - hpw*gw)
        // dw   = 1/det*(-hpw*gp + hpp*gw)
        // spp  = spp - dp
        // sww  = sww - dw
        const double det = hpp * hww - hpw * hpw;
        const double invd = 1.0 / det;
        if (                    //
            !isnormal(det) ||   //
            fabs(det) < 1e-12 * (fabs(hpp * hww) + fabs(hpw * hpw))) {
            goto catch_nan;
        }
        spp -= invd * (+hww * gp - hpw * gw);
        spp = fmod(spp, 2 * MATH_PI);
        sww -= invd * (-hpw * gp + hpp * gw);
    }
    // calculate snr - see
    if (1) {
        const double vrr1 =
            winSinefitSppPick(xxyy, nbody, ncol, laa, lbb, saa, sww,
            &spp);
        // see is BIASED HIGH, not unbiased at nnn-5: saa stays at its
        // sqrt(2)*sd guess, never refit, so a mis-phased sine adds ~saa^2/2 a
        // point. Monte-carlo r14 2026-12-18, pure noise: E[see^2]/sigma^2 =
        // 1.49/1.58/1.74 at nnn 42/64/252. betadog reads no see. vrr1 is a
        // raw sum, never negative; nnn <= 5 -> NAN -> sqlite NULL.
        wsf->see = (nnn > 5 ? sqrt(vrr1 / (nnn - 5)) : NAN);
    }
    // Canonicalize sww >= 0: sin(-w*t+p) == -sin(w*t-p).
    if (sww < 0) {
        sww = -sww;
        saa = -saa;
        spp = -spp;
    }
    // Canonicalize saa >= 0: sin(t) == -sin(t+pi).
    if (saa < 0) {
        saa = -saa;
        spp += MATH_PI;
    }
    spp = fmod(spp, 2 * MATH_PI);
    if (spp < 0) {
        spp += 2 * MATH_PI;
    }
    // save wsf
    wsf->saa = saa;
    wsf->spp = spp;
    wsf->sww = sww;
    return;
  catch_nan:
    wsf->saa = 0;
    wsf->see = 0;
    wsf->spp = 0;
    wsf->sww = 0;
}

SQLMATH_FUNC static void sql3_win_sinefit2_value(
    sqlite3_context * context
) {
// This function will calculate running simple-linear-regression
// and sine-regression as:
//     yy = laa + lbb*xx + saa*sin(sww*xx + spp)
    // dblwin - init
    DOUBLEWIN_AGGREGATE_CONTEXT(0);
    const WinSinefit *wsf = (WinSinefit *) dblwin_head;
    // dblwin - result
    doublearrayResult(context, dblwin_head,     //
        // If x-current == x-refit, then include extra data needed for refit.
        // This data is normally not included, due to memory performance.
        (int) (wsf->xxr == wsf->xxb     //
            ? dblwin->nhead + dblwin->nbody     //
            : dblwin->nhead), SQLITE_TRANSIENT);
}

SQLMATH_FUNC static void sql3_win_sinefit2_final(
    sqlite3_context * context
) {
// This function will calculate running simple-linear-regression
// and sine-regression as:
//     yy = laa + lbb*xx + saa*sin(sww*xx + spp)
    // dblwin - value
    sql3_win_sinefit2_value(context);
    // dblwin - init
    DOUBLEWIN_AGGREGATE_CONTEXT(0);
    // dblwin - cleanup
    doublewinAggfree(dblwinAgg);
}

SQLMATH_FUNC static void sql3_win_sinefit2_inverse(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will calculate running simple-linear-regression
// and sine-regression as:
//     yy = laa + lbb*xx + saa*sin(sww*xx + spp)
    UNUSED_PARAMETER(argc);
    UNUSED_PARAMETER(argv);
    // dblwin - init
    DOUBLEWIN_AGGREGATE_CONTEXT(0);
    dblwin->wnn = 1;
}

static void sql3_win_sinefit2_step(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will calculate running simple-linear-regression
// and sine-regression as:
//     yy = laa + lbb*xx + saa*sin(sww*xx + spp)
    static const int argc0 = 2;
    if (argc < argc0 + 2 || (argc - argc0) % 2) {
        sqlite3_result_error(context,
            "win_sinefit2 - wrong number of arguments", -1);
        return;
    }
    // dblwin - init
    const int ncol = (argc - argc0) / 2;
    if (ncol > 30) {
        sqlite3_result_error(context,
            "win_sinefit2 - too many columns for modeSnr bitmask", -1);
        return;
    }
    DOUBLEWIN_AGGREGATE_CONTEXT(ncol * WIN_SINEFIT_N);
    // dblwin - init argv
    const double xxr = sqlite3_value_double_or_nan(argv[1]);
    // modeSnr - bitmask, bit <ii> enables sine-fit on column <ii>. A
    // column with its bit clear gets winSinefitLnr only; its
    // saa/see/spp/sww stay 0, so predict_all degenerates to predict_lnr.
    const int modeSnr = sqlite3_value_int(argv[0]);
    argv += argc0;
    WinSinefit *wsf = NULL;
    const int waa = (int) dblwin->waa;
    const int wbb = (int) (dblwin->wnn ? dblwin->waa : dblwin->nbody);
    double *xxyy = NULL;
    for (int ii = 0; ii < ncol; ii += 1) {
        // dblwin - init xx, yy
        wsf = (WinSinefit *) dblwin_head + ii;
        sqlite3_value_double_or_prev(argv[0], &wsf->xxb);
        sqlite3_value_double_or_prev(argv[1], &wsf->yyb);
        // bugfix - Fix buffer-overlow, reading pointer past dblwin->nbody.
        if (dblwin->nbody) {
            xxyy = dblwin_body + ii * WIN_SINEFIT_STEP;
            wsf->xxa = WIN_SINEFIT_WSF_XX(waa);
            wsf->yya = WIN_SINEFIT_WSF_YY(waa);
        }
        wsf->wbb = wbb;
        wsf->xxr = xxr;
        const double xx = wsf->xxb;
        const double yy = wsf->yyb;
        // dblwin - push xx, yy
        DOUBLEWIN_AGGREGATE_PUSH(xx);
        DOUBLEWIN_AGGREGATE_PUSH(yy);
        // increment counter
        argv += 2;
    }
    // dblwin - calculate lnr, snr
    wsf = (WinSinefit *) dblwin_head;
    xxyy = dblwin_body;
    for (int ii = 0; ii < ncol; ii += 1) {
        wsf->nnn = dblwin->nbody / (ncol * WIN_SINEFIT_STEP);
        wsf->wnn = dblwin->wnn;
        // dblwin - calculate lnr
        winSinefitLnr(wsf);
        // dblwin - calculate snr
        if (modeSnr & (1 << ii)) {
            winSinefitSnr(wsf, xxyy, (int) dblwin->nbody, ncol);
        }
        // increment counter
        wsf += 1;
        xxyy += WIN_SINEFIT_STEP;
    }
    // dblwin - periodic resync to correct floating-point drift in window
    // mode; triggers once per full window-rotation (waa wraps to 0)
    if (dblwin->wnn && dblwin->waa == 0) {
        wsf = (WinSinefit *) dblwin_head;
        xxyy = dblwin_body;
        for (int ii = 0; ii < ncol; ii += 1) {
            winSinefitLnrFull(wsf, xxyy, (int) dblwin->nbody, ncol);
            wsf += 1;
            xxyy += WIN_SINEFIT_STEP;
        }
    }
}

SQLMATH_FUNC static void sql1_sinefit_extract_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will extract <val> from WinSinefit-object, with given <key>.
    UNUSED_PARAMETER(argc);
    // validate argv
    const int icol = sqlite3_value_int(argv[1]);
    if (sqlite3_value_type(argv[0]) != SQLITE_BLOB) {
        sqlite3_result_error(context,
            "sinefit_extract - 1st argument must be a sinefit-object blob",
            -1);
        return;
    }
    // blob before bytes, as in doublearray_extract; oom then fails the size
    // check, so no NULL test is needed
    const WinSinefit *blob0 = sqlite3_value_blob(argv[0]);
    const uint32_t bytes = (uint32_t) sqlite3_value_bytes(argv[0]);
    if (icol < 0) {
        sqlite3_result_error(context,
            "sinefit_extract - 2nd argument must be integer column >= 0", -1);
        return;
    }
    if (bytes < ((size_t) icol + 1) * WIN_SINEFIT_N * sizeof(double)) {
        sqlite3_result_error(context,
            "sinefit_extract"
            " - 1st argument as sinefit-object does not have enough columns",
            -1);
        return;
    }
    const WinSinefit *wsf = blob0 + icol;
    const char *key = (char *) sqlite3_value_text(argv[2]);
    if (key == NULL) {
        sqlite3_result_error(context,
            "sinefit_extract - 3rd argument 'key' must not be NULL", -1);
        return;
    }
    const char *keyList[] = {
        "laa",
        "lbb",
        //
        "mxx",
        "myy",
        "nnn",
        //
        "rrb",
        //
        "saa",
        "see",
        "spp",
        "sww",
        //
        "vxx",
        "vxy",
        "vyy",
        //
        "wbb",
        "wnn",
        //
        "xxa",
        "xxb",
        "xxr",
        "yya",
        "yyb"
    };
    for (int ii = 0; ii < WIN_SINEFIT_N; ii += 1) {
        if (strcmp(key, keyList[ii]) == 0) {
            sqlite3_result_double_or_null(context, ((double *) wsf)[ii]);
            return;
        }
    }
    // gaussian-normalized y-value
    if (strcmp(key, "gyy") == 0) {
        sqlite3_result_double_or_null(context,  //
            (wsf->yyb - wsf->myy) * sqrt((wsf->nnn - 1) / wsf->vyy));
        return;
    }
    // linest y-stdev.s2
    // linest y-stderr. dof = nnn-2: the lnr stage estimates laa and lbb.
    // NOTE: at nnn <= 2 this yields NULL rather than 0 - two points fit a
    // line exactly, so the error is undefined, not zero.
    if (strcmp(key, "lee") == 0) {
        sqlite3_result_double_or_null(context, sqrt(    //
                wsf->vyy        //
                * (1 - wsf->vxy * wsf->vxy / (wsf->vxx * wsf->vyy))     //
                / (wsf->nnn - 2)));
        return;
    }
    // linest pearson-correlation xy
    if (strcmp(key, "lxy") == 0) {
        sqlite3_result_double_or_null(context,
            wsf->vxy / sqrt(wsf->vxx * wsf->vyy));
        return;
    }
    // linest y-estimate
    if (strcmp(key, "lyy") == 0) {
        sqlite3_result_double_or_null(context, wsf->yyb - wsf->rrb);
        return;
    }
    // y-stdev.s1
    if (strcmp(key, "mee") == 0) {
        sqlite3_result_double_or_null(context,
            sqrt(wsf->vyy / (wsf->nnn - 1)));
        return;
    }
    // x-stdev.s1
    if (strcmp(key, "mxe") == 0) {
        sqlite3_result_double_or_null(context,
            sqrt(wsf->vxx / (wsf->nnn - 1)));
        return;
    }
    // predict simple-linear-regression + sine-wave
    if (strcmp(key, "predict_all") == 0) {
        const double xx = sqlite3_value_double(argv[3]);
        sqlite3_result_double_or_null(context, 0        //
            + wsf->laa + wsf->lbb * xx  //
            + wsf->saa * sin(fmod(wsf->sww * xx, 2 * MATH_PI) + wsf->spp));
        return;
    }
    // predict cosine-wave
    if (strcmp(key, "predict_cnr") == 0) {
        const double xx = sqlite3_value_double(argv[3]);
        sqlite3_result_double_or_null(context, 0        //
            + wsf->saa * cos(fmod(wsf->sww * xx, 2 * MATH_PI) + wsf->spp));
        return;
    }
    // predict cosine-wave normalized between -1, 1
    if (strcmp(key, "predict_cos") == 0) {
        const double xx = sqlite3_value_double(argv[3]);
        sqlite3_result_double_or_null(context, 0        //
            + cos(fmod(wsf->sww * xx, 2 * MATH_PI) + wsf->spp));
        return;
    }
    // predict simple-linear-regression
    if (strcmp(key, "predict_lnr") == 0) {
        const double xx = sqlite3_value_double(argv[3]);
        sqlite3_result_double_or_null(context, 0        //
            + wsf->laa + wsf->lbb * xx);
        return;
    }
    // predict sine-wave normalized between -1, 1
    if (strcmp(key, "predict_sin") == 0) {
        const double xx = sqlite3_value_double(argv[3]);
        sqlite3_result_double_or_null(context, 0        //
            + sin(fmod(wsf->sww * xx, 2 * MATH_PI) + wsf->spp));
        return;
    }
    // predict sine-wave
    if (strcmp(key, "predict_snr") == 0) {
        const double xx = sqlite3_value_double(argv[3]);
        sqlite3_result_double_or_null(context, 0        //
            + wsf->saa * sin(fmod(wsf->sww * xx, 2 * MATH_PI) + wsf->spp));
        return;
    }
    // sine period
    if (strcmp(key, "stt") == 0) {
        sqlite3_result_double_or_null(context, 2 * MATH_PI / wsf->sww);
        return;
    }
    // sine y-estimate
    if (strcmp(key, "syy") == 0) {
        sqlite3_result_double_or_null(context, 0        //
            + wsf->yyb - wsf->rrb       //
            + wsf->saa * sin(fmod(wsf->sww * wsf->xxb,
                    2 * MATH_PI) + wsf->spp));
        return;
    }
    sqlite3_result_error(context,
        "sinefit_extract - 3rd argument is invalid key", -1);
}

SQLMATH_FUNC static void sql1_sinefit_refitlast_func(
    sqlite3_context * context,
    int argc,
    sqlite3_value ** argv
) {
// This function will refit last datapoint.
    static const int argc0 = 1;
    // validate argv - r1 2026-12-18: before any argv read, since argc -1
    // lets SINEFIT_REFITLAST() run with no argv slot; argv[0] stays valid for
    // the call and is memcpy'd into wsf0, so it needs no sqlite3_value_dup
    const int ncol = (argc - argc0) / 2;
    if (argc < argc0 + 2 || argc != argc0 + ncol * 2) {
        goto catch_error;
    }
    // Reject non-blob.
    if (sqlite3_value_type(argv[0]) != SQLITE_BLOB) {
        sqlite3_result_error(context,
            "sinefit_refitlast - 1st argument must be a sinefit-object blob",
            -1);
        return;
    }
    // blob before bytes - oom gives 0 bytes, failing the size check below
    const WinSinefit *blob0 = sqlite3_value_blob(argv[0]);
    const uint32_t bytes = (uint32_t) sqlite3_value_bytes(argv[0]);
    if (bytes < ncol * WIN_SINEFIT_N * sizeof(double)) {
        sqlite3_result_error(context,
            "sinefit_refitlast"
            " - 1st argument as sinefit-object does not have enough columns",
            -1);
        return;
    }
    // Validate nnn as double before casting - the blob is untrusted
    // user-input, and (int) of nan/inf/huge-double is undefined-behavior.
    const double nnn = blob0->nnn;
    const double nbodyDbl = nnn * ncol * WIN_SINEFIT_STEP;
    if (!isfinite(nnn) || nnn < 1 || nnn != floor(nnn) ||
        nbodyDbl > (double) (SIZEOF_BLOB_MAX / sizeof(double)) ||
        bytes != (ncol * WIN_SINEFIT_N + (int) nbodyDbl) * sizeof(double)) {
        sqlite3_result_error(context,
            "sinefit_refitlast"
            " - 1st argument as sinefit-object is malformed", -1);
        return;
    }
    const int nbody = (int) nbodyDbl;
    // Validate wbb as double before casting, and require alignment to a
    // row-boundary - an unaligned wbb reads in-bounds but off-field.
    // r2 2026-12-18: checked on blob0, before malloc, so no exit frees.
    const double wbbDbl = blob0->wbb;
    if (!(isfinite(wbbDbl) && wbbDbl >= 0 && wbbDbl == floor(wbbDbl) &&
            wbbDbl + ncol * WIN_SINEFIT_STEP <= nbody &&
            fmod(wbbDbl, ncol * WIN_SINEFIT_STEP) == 0)) {
        goto catch_error;
    }
    const int wbb = (int) wbbDbl;
    // init wsf0
    WinSinefit *wsf0 = sqlite3_malloc(bytes);
    if (wsf0 == NULL) {
        sqlite3_result_error_nomem(context);
        return;
    }
    memcpy(wsf0, blob0, bytes);
    // dblwin - calculate lnr, snr
    WinSinefit *wsf = wsf0;
    argv += argc0;
    double *xxyy = (double *) (wsf0 + ncol);
    for (int ii = 0; ii < ncol; ii += 1) {
        wsf->wnn = 1;
        wsf->xxa = WIN_SINEFIT_WSF_XX(wbb);
        wsf->yya = WIN_SINEFIT_WSF_YY(wbb);
        sqlite3_value_double_or_prev(argv[0], &wsf->xxb);
        sqlite3_value_double_or_prev(argv[1], &wsf->yyb);
        WIN_SINEFIT_WSF_XX(wbb) = wsf->xxb;
        WIN_SINEFIT_WSF_YY(wbb) = wsf->yyb;
        // fprintf(stderr, "wb=%d x=%f y=%f\n", (int) wbb, wsf->xxb, wsf->yyb);
        // dblwin - calculate lnr
        winSinefitLnr(wsf);
        // dblwin - calculate snr
        // sww is exactly 0 when the column was never sine-fit - either its
        // modeSnr bit was clear in win_sinefit2, or the fit hit catch_nan.
        // Skip it, so refitlast reproduces how the blob was built instead
        // of cold-fitting a column nobody reads.
        if (wsf->sww != 0) {
            winSinefitSnr(wsf, xxyy, nbody, ncol);
        }
        // increment counter
        argv += 2;
        wsf += 1;
        xxyy += WIN_SINEFIT_STEP;
    }
    // dblwin - result
    doublearrayResult(context, (double *) wsf0, bytes / sizeof(double),
        sqlite3_free);
    return;
  catch_error:
    sqlite3_result_error(context, "sinefit_refitlast - invalid arguments",
        -1);
}

// SQLMATH_FUNC sql3_win_sinefit2_func - end

// file sqlmath_base - init
int sqlite3_sqlmath_base_init(
    sqlite3 * db,
    char **pzErrMsg,
    const sqlite3_api_routines * pApi
) {
    UNUSED_PARAMETER(pApi);
    UNUSED_PARAMETER(pzErrMsg);
    int errcode = 0;
    //
    SQL_CREATE_FUNC1(castrealornull, 1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(castrealorzero, 1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(casttextorempty, 1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(coinflip_extract, 3, 0);
    SQL_CREATE_FUNC1(copyblob, 1, 0);
    SQL_CREATE_FUNC1(doublearray_extract, 2, 0);
    SQL_CREATE_FUNC1(doublearray_jsonfrom, 1, 0);
    SQL_CREATE_FUNC1(doublearray_jsonto, 1, 0);
    SQL_CREATE_FUNC1(gzip_compress, 1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(gzip_uncompress, 1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(idateadd, -1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(idatefrom, -1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(idatefromepoch, -1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(idateto, -1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(idatetoepoch, -1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(idateymdfrom, -1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(idateymdfromepoch, -1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(lgbm_dlopen, 1, 0);
    SQL_CREATE_FUNC1(random1, 0, 0);
    SQL_CREATE_FUNC1(roundorzero, 2, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(sinefit_extract, 4, 0);
    SQL_CREATE_FUNC1(sinefit_refitlast, -1, 0);
    SQL_CREATE_FUNC1(squared, 1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC1(throwerror, 1, SQLITE_DETERMINISTIC);
    SQL_CREATE_FUNC2(columntype, 1, 0);
    SQL_CREATE_FUNC2(lgbm_trainfromtable, -1, 0);
    SQL_CREATE_FUNC3(lgbm_predictfortable, -1, 0);
    SQL_CREATE_FUNC2(stdev, 1, 0);
    SQL_CREATE_FUNC3(win_coinflip2, -1, 0);
    SQL_CREATE_FUNC3(win_quantile2, -1, 0);
    SQL_CREATE_FUNC3(win_sinefit2, -1, 0);
    return 0;
}
#endif                          // SRC_SQLMATH_BASE_C2
/*
file sqlmath_base - end
*/


/*
file sqlmath_nodejs - start
*/
#if defined(SRC_SQLMATH_NODEJS_C2)


#if defined(UNDEFINED)          // cpplint-hack
#   include <cstdio>
#endif


// file sqlmath_nodejs - assert
static int napiAssertOk(
    napi_env env,
    const char *func,
    const char *file,
    int line,
    int errcode
) {
// This function will assert <errcode> == napi_ok.
// derived from https://github.com/nodejs/node-addon-api/blob/3.2.1/napi-inl.h
// typedef struct {
//   const char* error_message;
//   void* engine_reserved;
//   uint32_t engine_error_code;
//   napi_status error_code;
// } napi_extended_error_info;
    if (errcode == napi_ok) {
        return errcode;
    }
    // declare var
    static char errbuf[256] = { 0 };
    bool is_exception_pending;
    const napi_extended_error_info *info;
    napi_value val = NULL;
    // We must retrieve the last error info before doing anything else, because
    // doing anything else will replace the last error info.
    errcode = napi_get_last_error_info(env, &info);
    NAPI_ASSERT_FATAL(errcode == 0, "napi_get_last_error_info");
    errcode = napi_is_exception_pending(env, &is_exception_pending);
    NAPI_ASSERT_FATAL(errcode == 0, "napi_is_exception_pending");
    // A pending exception takes precedence over any internal error status.
    if (is_exception_pending) {
        errcode = napi_get_and_clear_last_exception(env, &val);
        NAPI_ASSERT_FATAL(errcode == 0, "napi_get_and_clear_last_exception");
        napi_throw(env, val);
        return errcode;
    }
    snprintf(errbuf, sizeof(errbuf),    //
        "%s\n    at %s (%s:%d)",        //
        (info->error_message != NULL    //
            ? info->error_message       //
            : "error in native code"),  //
        func, file, line);
    errcode = napi_throw_error(env, NULL, errbuf);
    NAPI_ASSERT_FATAL(errcode == 0, "napi_throw_error");
    return errcode;
}


// file sqlmath_nodejs - promise
static napi_value jsbatonSetArraybuffer(
    napi_env env,
    napi_callback_info info
) {
// This function will set arraybuffer to <baton> at <bufi>.
    // declare var
    Jsbuffer *buf = NULL;
    int32_t bufi = 0;
    // init argv, baton
    NAPI_PARSE_ARGV(jsbatonSetArraybuffer, 3);
    // init bufi
    errcode = napi_get_value_int32(env, argv[1], &bufi);
    NAPI_ASSERT_OK();
    // set arraybuffer
    buf = &(baton->bufv[(size_t) bufi]);
    errcode =
        napi_get_arraybuffer_info(env, argv[2], (void **) &(buf->buf),
        (size_t *) & (buf->len));
    NAPI_ASSERT_OK();
    return argv[0];
}

static napi_value jsbatonStealCbuffer(
    napi_env env,
    napi_callback_info info
) {
// This function will reference-steal c-buffer from <baton> at <bufi>
// as a string, and free it.
// r3 2026-12-18: the arraybuffer mode had no consumer; cut. argv[2], once
// modestr, is still parsed and ignored, so js and a prebuilt addon of either
// age agree on the arity - a change broke every query on a stale addon.
    napi_value result = NULL;
    // init argv, baton
    NAPI_PARSE_ARGV(jsbatonStealCbuffer, 3);
    // init bufi
    int32_t bufi = 0;
    errcode = napi_get_value_int32(env, argv[1], &bufi);
    NAPI_ASSERT_OK();
    // init sqlite-buffer
    Jsbuffer *sqlite_buf = &(baton->bufv[(size_t) bufi]);
    // reference-steal sqlite-buffer to nodejs-string
    errcode = napi_create_string_utf8(env,      // napi_env env
        (char *) sqlite_buf->buf,       // const char* str
        (size_t) sqlite_buf->len,       // size_t length
        &result);               // napi_value* result
    sqlite3_free((void *) sqlite_buf->buf);
    sqlite_buf->buf = 0;
    sqlite_buf->len = 0;
    NAPI_ASSERT_OK();
    return result;
}

static void jspromiseExecute(
    napi_env env,
    void *data
) {
// This function will execute dbCall() in a thread.
    UNUSED_PARAMETER(env);
    dbCall((Jsbaton *) data);
}

static void jspromiseResolve(
    napi_env env,
    napi_status errcode,
    void *data
) {
// This function runs on the main thread after `jspromiseExecute` exits.
    NAPI_ASSERT_FATAL(errcode == 0, __func__);
    // init baton
    Jsbaton *baton = (Jsbaton *) data;
    // declare var
    napi_ref ref = (void *) baton->napi_argv;
    napi_value val = NULL;
    uint32_t refcount = 1;
    // read the value before unref makes the reference weak [r9 2026-12-18]
    errcode =
        napi_get_reference_value(env, ref, (napi_value *) & baton->napi_argv);
    NAPI_ASSERT_FATAL(errcode == 0, "napi_get_reference_value");
    // dereference result to allow gc
    errcode = napi_reference_unref(env, ref, &refcount);
    NAPI_ASSERT_FATAL(errcode == 0, "napi_reference_unref");
    NAPI_ASSERT_FATAL(refcount == 0, "memory leak");
    errcode = napi_delete_reference(env, ref);
    NAPI_ASSERT_FATAL(errcode == 0, "napi_delete_reference");
    // Resolve or reject the promise associated with the deferred depending on
    // whether the asynchronous action succeeded.
    if (jsbatonGetErrmsg(baton)[0] != '\x00') {
        // create error
        errcode =
            napi_create_string_utf8(env, jsbatonGetErrmsg(baton),
            NAPI_AUTO_LENGTH, &val);
        NAPI_ASSERT_FATAL(errcode == 0, "napi_create_string_utf8");
        errcode = napi_create_error(env, NULL, val, &val);
        NAPI_ASSERT_FATAL(errcode == 0, "napi_create_error");
        // reject promise with error
        errcode =
            napi_reject_deferred(env, (void *) baton->napi_deferred, val);
        NAPI_ASSERT_FATAL(errcode == 0, "napi_reject_deferred");
    } else {
        errcode =
            napi_resolve_deferred(env, (void *) baton->napi_deferred,
            (void *) baton->napi_argv);
        NAPI_ASSERT_FATAL(errcode == 0, "napi_resolve_deferred");
    }
    // Clean up the work item associated with this run.
    errcode = napi_delete_async_work(env, (void *) baton->napi_work);
    NAPI_ASSERT_FATAL(errcode == 0, "napi_delete_async_work");
    // Set both values to NULL so JavaScript can order a new run of the thread.
    baton->napi_argv = 0;
    baton->napi_deferred = 0;
    baton->napi_work = 0;
}

static napi_value jspromiseCreate(
    napi_env env,
    napi_callback_info info
) {
// Create a deferred promise and an async queue work item.
    //
    // Create baton for passing data between nodejs <-> c.
    // declare var
    napi_value promise = NULL;
    // init argv, baton
    NAPI_PARSE_ARGV(jspromiseCreate, 3);
    // Ensure that no work is currently in progress - before napi_argv is
    // overwritten, so a firing guard leaks nothing [r2 2026-12-18].
    if (baton->napi_work) {
        napi_throw_error(env, NULL,
            "sqlmath._jspromiseCreate"
            " - Only one work item must exist at a time");
        return NULL;
    }
    // init napi_argv
    baton->napi_argv = (int64_t) argv[1];
    //
    // Create nodejs-promise.
    // reference result to prevent gc
    errcode = napi_create_reference(env,        // napi_env env
        (void *) baton->napi_argv,      // napi_value value
        1,                      // uint32_t initial_refcount
        (napi_ref *) & baton->napi_argv);       // napi_ref* result
    NAPI_ASSERT_OK();
    // Create a deferred promise which we will resolve at the completion of the
    // work.
    errcode =
        napi_create_promise(env, (napi_deferred *) & (baton->napi_deferred),
        &promise);
    NAPI_ASSERT_OK();
    //
    // Execute dbCall() inside nodejs-promise.
    // Create an async work item, passing in the addon data, which will give the
    // worker thread access to the above-created deferred promise.
    errcode = napi_create_async_work(env,       // napi_env env,
        NULL,                   // napi_value async_resource,
        argv[2],                // napi_value async_resource_name,
        jspromiseExecute,       // napi_async_execute_callback execute,
        jspromiseResolve,       // napi_async_complete_callback complete,
        baton,                  // void* data,
        // napi_async_work* result);
        (napi_async_work *) & (baton->napi_work));
    NAPI_ASSERT_OK();
    // Queue the work item for execution.
    errcode = napi_queue_async_work(env, (void *) baton->napi_work);
    NAPI_ASSERT_OK();
    // This causes created `promise` to be returned to JavaScript.
    return promise;
}


// file sqlmath_nodejs - init
napi_value napi_module_sqlmath_init(
    napi_env env,
    napi_value exports
) {
// typedef struct {
//   // One of utf8name or name should be NULL.
//   const char* utf8name;
//   napi_value name;
//
//   napi_callback method;
//   napi_callback getter;
//   napi_callback setter;
//   napi_value value;
//
//   napi_property_attributes attributes;
//   void* data;
// } napi_property_descriptor;
    // declare var
    int errcode = 0;
    const napi_property_descriptor propList[] = {
        NAPI_CREATE_FUNCTION(jsbatonSetArraybuffer),
        NAPI_CREATE_FUNCTION(jsbatonStealCbuffer),
        NAPI_CREATE_FUNCTION(jspromiseCreate),
    };
    errcode = napi_define_properties(env, exports,
        sizeof(propList) / sizeof(napi_property_descriptor), propList);
    NAPI_ASSERT_OK();
    // init sqlite
    errcode = sqlite3_initialize();
    NAPI_ASSERT_OK();
    return exports;
}

NAPI_MODULE(NODE_GYP_MODULE_NAME, napi_module_sqlmath_init);
#endif                          // SQLMATH_NODEJS_C2
/*
file sqlmath_nodejs - end
*/


/*
file sqlmath_python - start
*/
#if defined(SRC_SQLMATH_PYTHON_C2)


// Fix c-header conflict between dlfcn.h and Python.h.
#undef _POSIX_C_SOURCE
#include <Python.h>


static PyObject *pybatonSetMemoryview(
    PyObject * self,
    PyObject * args
) {
// This function will set memoryview to <baton> at <bufi>.
    UNUSED_PARAMETER(self);
    // init baton, bufi
    int bufi = 0;
    //
    // init baton
    // _sqlmath.pybatonSetMemoryview(baton, bufi[0], val)
    // "i", not "l" - r2 2026-12-18: "l" wrote an 8-byte long into int bufi
    PY_ARG_PARSE(2, args, "y*iy*", pybuf, &bufi, &(pybuf[1]));
    //
    // set memoryview
    Jsbuffer *buf = &(baton->bufv[(size_t) bufi]);
    buf->buf = (int64_t) pybuf[1].buf;
    buf->len = pybuf[1].len;
    PyBuffer_Release(&(pybuf[1]));
    Py_RETURN_NONE;
}


// static PyObject *pybatonStealCbuffer - beg
typedef struct {
    PyObject_HEAD char *buf;
    Py_ssize_t len;
} PybatonStruct;

static void Pybaton_dealloc(
    PybatonStruct * self
) {
    sqlite3_free(self->buf);
    Py_TYPE(self)->tp_free((PyObject *) self);
}

static int Pybaton_getbuffer(
    PybatonStruct * self,
    Py_buffer * view,
    int flags
) {
    return PyBuffer_FillInfo(   //
        view,                   // view
        (PyObject *) self,      // exporter
        self->buf,              // buf
        self->len,              // len
        0,                      // readonly
        flags);                 // flags
}

static int Pybaton_init(
    PyObject * self,
    PyObject * args,
    PyObject * kwds
) {
    UNUSED_PARAMETER(kwds);
    Py_ssize_t len;
    if (!PyArg_ParseTuple(args, "n", &len))
        return -1;
    // no int casts - 2^32 + 16 truncated to 16 [r3 2026-12-18]
    if (len <= 0) {
        PyErr_SetString(PyExc_ValueError, "Buffer len must be positive");
        return -1;
    }
    PybatonStruct *self2 = (PybatonStruct *) self;
    // Allocate the persistent memory in C-land.
    self2->buf = sqlite3_malloc64(len);
    if (self2->buf == NULL) {
        PyErr_NoMemory();
        return -1;
    }
    // Zero-initialize for safety.
    memset(self2->buf, 0, len);
    self2->len = len;
    return 0;
}

static PyBufferProcs Pybaton_as_buffer = {
    .bf_getbuffer = (getbufferproc) Pybaton_getbuffer,
    .bf_releasebuffer = NULL,
};

static PyTypeObject PyBaton = {
    PyVarObject_HEAD_INIT(NULL, 0)
        .tp_name = "_sqlmath.PyBaton",
    .tp_basicsize = sizeof(PybatonStruct),
    .tp_dealloc = (destructor) Pybaton_dealloc,
    //
    .tp_as_buffer = &Pybaton_as_buffer,
    .tp_flags = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE,
    .tp_init = (initproc) Pybaton_init,
    // .tp_new is set at runtime.
};

static PyObject *pybatonStealCbuffer(
    PyObject * self,
    PyObject * args
) {
// This function will reference-steal sqlite-buffer from <baton> at <bufi>
// as a str, and free it.
// r3 2026-12-18: the buffer mode had no consumer; cut. The ignored 3rd arg
// keeps the arity, as in jsbatonStealCbuffer.
    UNUSED_PARAMETER(self);
    // init baton, bufi
    int bufi = 0;
    int ignore = 0;
    //
    // init baton
    // json_raw = _sqlmath.pybatonStealCbuffer(baton, 0, 1)
    PY_ARG_PARSE(1, args, "y*ii", pybuf, &bufi, &ignore);
    //
    // init sqlite-buffer
    Jsbuffer *sqlite_buf = &(baton->bufv[(size_t) bufi]);
    // reference-steal sqlite-buffer to python-str
    PyObject *python_str = PyUnicode_Decode(    //
        (char *) sqlite_buf->buf,       //
        sqlite_buf->len,        //
        "utf-8",                //
        // replace, as node's TextDecoder - invalid utf-8 raised
        "replace");
    sqlite3_free((void *) sqlite_buf->buf);
    sqlite_buf->buf = 0;
    sqlite_buf->len = 0;
    return python_str;
}

// static PyObject *pybatonStealCbuffer - end


static PyObject *pydbCall(
    PyObject * self,
    PyObject * args
) {
    UNUSED_PARAMETER(self);
    //
    // Create baton for passing data between nodejs <-> c.
    //
    // init baton
    // _sqlmath.pydbCall(baton)
    PY_ARG_PARSE(1, args, "y*", pybuf);
    //
    // Execute dbCall().
    dbCall(baton);
    if (jsbatonGetErrmsg(baton)[0] != '\x00') {
        PyErr_SetString(PyExc_RuntimeError, jsbatonGetErrmsg(baton));
        return NULL;
    }
    Py_RETURN_NONE;
}


// file sqlmath_python - init
static PyMethodDef SqlmathMethods[] = {
    {"pybatonSetMemoryview", pybatonSetMemoryview, METH_VARARGS, NULL},
    {"pybatonStealCbuffer", pybatonStealCbuffer, METH_VARARGS, NULL},
    {"pydbCall", pydbCall, METH_VARARGS, NULL},
    {NULL, NULL, 0, NULL}       // sentinel
};

static struct PyModuleDef _sqlmathmodule = {
    PyModuleDef_HEAD_INIT,
    // name of module
    "_sqlmath",
    // module documentation, may be NULL
    NULL,
    // size of per-interpreter state of the module,
    // or -1 if the module keeps state in global variables.
    -1,
    SqlmathMethods,
    NULL,
    NULL,
    NULL,
    NULL
};

PyMODINIT_FUNC PyInit__sqlmath(
    void
) {
    // Initialize tp_new at runtime to avoid DLL linkage issues on Windows.
    PyBaton.tp_new = PyType_GenericNew;
    if (PyType_Ready(&PyBaton) < 0) {
        return NULL;
    }
    int rc = sqlite3_initialize();
    if (rc != SQLITE_OK) {
        PyErr_SetString(PyExc_ImportError, sqlite3_errstr(rc));
        return NULL;
    }
    PyObject *module = PyModule_Create(&_sqlmathmodule);
    if (module == NULL)
        return NULL;
    Py_INCREF(&PyBaton);
    if (PyModule_AddObject(module, "PyBaton", (PyObject *) & PyBaton) < 0) {
        Py_DECREF(&PyBaton);
        Py_DECREF(module);
        return NULL;
    }
    return module;
}
#endif                          // SRC_SQLMATH_PYTHON_C2
/*
file sqlmath_python - end
*/
#endif                          // SRC_SQLMATH_H2
