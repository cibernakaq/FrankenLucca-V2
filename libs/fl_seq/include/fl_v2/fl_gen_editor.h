/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Zero-malloc formal-language editors & full FL-PAT v2 live-coding algebra compiler. */

#ifndef FL_V2_GEN_EDITOR_H
#define FL_V2_GEN_EDITOR_H

#include <stdint.h>

#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_FLPAT_RECIPES     12u
#define FL_FLPAT_MAX_LEN     128u
#define FL_FORM_MAX_TOKENS   16u

typedef struct fl_flpat_tok {
    uint8_t note;
    uint8_t is_drum;
    uint8_t is_rest;
    uint8_t chance;   /* [0..100] */
    uint8_t nchord;   /* [0..4] */
    uint8_t notes[4];
    uint8_t ratchet;  /* [1..8] */
    uint8_t slow_n;   /* [1..16] */
} fl_flpat_tok_t;

typedef struct fl_form_token {
    char    letter;   /* 'A'..'Z' */
    uint8_t bars;     /* [1..64] */
    uint8_t prime;    /* 1 if A' variation */
    uint8_t rsv;
} fl_form_token_t;

/** Return static display name string from `fl_flpat_recipe_name`. [Thread-safe] */
const char *fl_flpat_recipe_name(uint32_t idx);
const char *fl_flpat_recipe_text(uint32_t idx);

/* Full FL-PAT v2 compiler: notes, chords (c4,e4,g4), drums, Euclid x(k,n[,r]),
 * ratchet *N, cycle slow /N, sub-steps [a b], alternation <a b c>, prob ?p, rev. */
int fl_euclid_hit_canonical(uint32_t step, uint32_t k, uint32_t n, uint32_t rot);
int fl_flpat_compile_ex(const char *expr, uint32_t target_len, uint32_t cycle_idx,
                        fl_flpat_tok_t *out_steps, uint32_t max_steps);
/** Core API `fl_flpat_compile_to_seq` (see header contract & docs/ACADEMIC_REFERENCES.md). */
int fl_flpat_compile_to_seq(const char *expr, fl_seq_t *seq, uint32_t track,
                            uint32_t target_len, uint32_t cycle_idx);

/* Zero-malloc Xenakis Sieve parser: expr := term ('|' term)*, term := unary ('&' unary)*,
 * unary := '!' unary | '(' expr ')' | uint '@' uint. Returns 0 on OK, 2=syntax, 3=range, 4=paren. */
uint8_t  fl_gedit_eval_sieve(const char *expr, uint32_t len, uint32_t n_steps,
                             uint8_t *out_mask, uint32_t *out_hits, uint8_t *out_err_col);

/* CA1D (R0..255), LIFE2D (B.../S...), L-System & FORM blueprint parsers. */
int      fl_gedit_parse_ca1d(const char *expr, uint32_t len, uint32_t *out_rule, uint8_t *out_col);
int      fl_gedit_validate_life2d(const char *expr, uint32_t len);
int      fl_gedit_validate_lsys(const char *expr, uint32_t len,
                                uint32_t *out_hits, uint8_t *out_bad_col);
/** Schema-validated serializer/parser `fl_gedit_parse_form_ext`. [Control thread] */
uint32_t fl_gedit_parse_form_ext(const char *expr, uint32_t len,
                                 fl_form_token_t *out_tokens, uint32_t max_tokens,
                                 uint8_t *out_form_id);
/** Update configuration or parameter state via `fl_gedit_set_nibble`. [Control/RT] */
void     fl_gedit_set_nibble(uint8_t *packed, uint32_t idx, uint8_t val);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_GEN_EDITOR_H */
