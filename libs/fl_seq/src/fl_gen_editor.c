/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Full FL-PAT v2 compiler, Xenakis Sieve parser, CA1D, LIFE2D, L-SYS & FORM blueprint parser. */

#include "fl_v2/fl_gen_editor.h"

#include <string.h>

static const char *const k_flpat_names[FL_FLPAT_RECIPES] = {
    "EUCLID 3/8", "BOOMBAP", "CITYPOP", "TRAP HAT", "HOUSE 4X4", "AFRO 5/16",
    "JAZZ RIDE", "ACID BASS", "CHORD STAB", "HUAYNO", "NUMETAL", "AMBIENT"
};

static const char *const k_flpat_texts[FL_FLPAT_RECIPES] = {
    "bd(3,8) sn(2,8,2)",
    "bd ~ ~ bd ~ sn ~ ~",
    "c3 ~ c4 g3 ~ bb3 ~ c4",
    "hh*4 hh*2 hh*8 hh?0.6",
    "bd ~ bd ~ bd ~ bd ~",
    "cp(5,16) bd(3,16)",
    "oh ~ oh oh ~ oh ~ oh",
    "c2 c2 eb2 ~ g2 f2 c2 ~",
    "(c4,eb4,g4) ~ (f4,ab4,c5) ~",
    "a3 a3 c4 e4 d4 c4 a3 ~",
    "a1 ~ a1 ~ a1 c2 a1 ~",
    "c4?0.7 ~ <e4 f4 g4>?0.6 ~ g4?0.8 ~"
};

const char *fl_flpat_recipe_name(uint32_t idx) { return k_flpat_names[idx % FL_FLPAT_RECIPES]; }
const char *fl_flpat_recipe_text(uint32_t idx) { return k_flpat_texts[idx % FL_FLPAT_RECIPES]; }

int fl_euclid_hit_canonical(uint32_t step, uint32_t k, uint32_t n, uint32_t rot)
{
    uint32_t p;
    if (n == 0u || k == 0u) { return 0; }
    if (k >= n) { return 1; }
    p = (step + n - (rot % n)) % n;
    return (((p * k) % n) < k) ? 1 : 0;
}

static int fp_is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static int fp_is_digit(char c) { return c >= '0' && c <= '9'; }

static int fp_parse_num(const char **p)
{
    int v = 0;
    while (fp_is_digit(**p)) {
        if (v < 10000) {
            v = v * 10 + (int)(**p - '0');
        }
        (*p)++;
    }
    return v;
}

static int fp_parse_atom(const char **p, fl_flpat_tok_t *out)
{
    const char *s = *p;
    char nc;
    static const int8_t k_base[7] = { 9, 11, 0, 2, 4, 5, 7 };

    memset(out, 0, sizeof(*out));
    out->chance = 100u;
    out->ratchet = 1u;
    out->slow_n = 1u;

    if (*s == '~' || *s == '.') {
        out->is_rest = 1u;
        *p = s + 1;
        return 1;
    }
    if (*s == '(') {
        s++;
        while (*s != '\0' && *s != ')' && out->nchord < 4u) {
            fl_flpat_tok_t sub;
            while (fp_is_space(*s) || *s == ',') { s++; }
            if (*s == ')') { break; }
            if (!fp_parse_atom(&s, &sub) || sub.is_rest) { break; }
            out->notes[out->nchord++] = sub.note;
        }
        if (*s == ')') { s++; }
        if (out->nchord == 0u) { return 0; }
        out->note = out->notes[0];
        *p = s;
        return 1;
    }
    if (s[0] != '\0' && s[1] != '\0') {
        char c0 = (s[0] >= 'A' && s[0] <= 'Z') ? (char)(s[0] + 32) : s[0];
        char c1 = (s[1] >= 'A' && s[1] <= 'Z') ? (char)(s[1] + 32) : s[1];
        int d = -1;
        if (c0 == 'b' && c1 == 'd') { d = 0; }
        else if (c0 == 's' && c1 == 'n') { d = 1; }
        else if (c0 == 'c' && c1 == 'p') { d = 2; }
        else if (c0 == 'h' && c1 == 'h') { d = 3; }
        else if (c0 == 'o' && c1 == 'h') { d = 4; }
        else if (c0 == 'l' && c1 == 't') { d = 5; }
        else if (c0 == 'm' && c1 == 't') { d = 6; }
        else if (c0 == 'h' && c1 == 't') { d = 7; }
        if (d >= 0) {
            out->is_drum = 1u;
            out->note = (uint8_t)d;
            out->notes[0] = (uint8_t)d;
            out->nchord = 1u;
            *p = s + 2;
            return 1;
        }
    }
    nc = (*s >= 'A' && *s <= 'Z') ? (char)(*s + 32) : *s;
    if (nc >= 'a' && nc <= 'g') {
        int pc = (int)k_base[nc - 'a'];
        int oct, midi;
        s++;
        if (*s == '#') { pc++; s++; }
        else if (*s == 'b') { pc--; s++; }
        oct = fp_is_digit(*s) ? fp_parse_num(&s) : 4;
        midi = (oct + 1) * 12 + pc;
        if (midi < 0) { midi = 0; }
        if (midi > 127) { midi = 127; }
        out->note = (uint8_t)midi;
        out->notes[0] = (uint8_t)midi;
        out->nchord = 1u;
        *p = s;
        return 1;
    }
    return 0;
}

static void fp_parse_mods(const char **p, fl_flpat_tok_t *tok)
{
    for (;;) {
        if (**p == '*') {
            int rep;
            (*p)++;
            rep = fp_parse_num(p);
            if (rep < 1) { rep = 1; }
            if (rep > 8) { rep = 8; }
            tok->ratchet = (uint8_t)rep;
        } else if (**p == '/') {
            int sn;
            (*p)++;
            sn = fp_parse_num(p);
            if (sn < 1) { sn = 1; }
            if (sn > 16) { sn = 16; }
            tok->slow_n = (uint8_t)sn;
        } else if (**p == '?') {
            (*p)++;
            if ((*p)[0] == '0' && (*p)[1] == '.') {
                int frac;
                (*p) += 2;
                frac = fp_is_digit(**p) ? (int)(*(*p)++ - '0') * 10 : 50;
                tok->chance = (uint8_t)(frac < 0 ? 0 : (frac > 100 ? 100 : frac));
            } else {
                int pv = fp_parse_num(p);
                tok->chance = (uint8_t)(pv > 100 ? 100 : pv);
            }
        } else {
            break;
        }
    }
}

int fl_flpat_compile_ex(const char *expr, uint32_t target_len, uint32_t cycle_idx,
                        fl_flpat_tok_t *out_steps, uint32_t max_steps)
{
    fl_flpat_tok_t seq[64];
    uint32_t nseq = 0u, i;
    int any_euclid = 0, hits = 0, do_rev = 0;
    const char *p = expr;

    if (expr == NULL || expr[0] == '\0' || out_steps == NULL || max_steps == 0u) {
        return -1;
    }
    if (target_len < 1u) { target_len = 16u; }
    if (target_len > max_steps) { target_len = max_steps; }
    for (i = 0u; i < target_len; ++i) {
        memset(&out_steps[i], 0, sizeof(fl_flpat_tok_t));
        out_steps[i].is_rest = 1u;
        out_steps[i].chance = 100u;
        out_steps[i].ratchet = 1u;
        out_steps[i].slow_n = 1u;
    }

    while (*p != '\0') {
        fl_flpat_tok_t tok;
        while (fp_is_space(*p)) { p++; }
        if (*p == '\0') { break; }

        if ((p[0] == 'r' || p[0] == 'R') && (p[1] == 'e' || p[1] == 'E') &&
            (p[2] == 'v' || p[2] == 'V') && (p[3] == '\0' || fp_is_space(p[3]))) {
            do_rev = 1;
            p += 3;
            continue;
        }
        if (*p == '<') {
            fl_flpat_tok_t alts[16];
            fl_flpat_tok_t picked;
            uint32_t na = 0u;
            p++;
            while (*p != '\0' && *p != '>') {
                fl_flpat_tok_t at;
                while (fp_is_space(*p)) { p++; }
                if (*p == '>' || *p == '\0') { break; }
                if (!fp_parse_atom(&p, &at)) { return -1; }
                fp_parse_mods(&p, &at);
                if (na < 16u) { alts[na++] = at; }
            }
            if (*p != '>' || na == 0u) { return -1; }
            p++;
            picked = alts[cycle_idx % na];
            fp_parse_mods(&p, &picked);
            if (picked.slow_n > 1u && (cycle_idx % picked.slow_n) != 0u) {
                picked.is_rest = 1u;
            }
            if (nseq < 64u) { seq[nseq++] = picked; }
            continue;
        }
        if (*p == '[') {
            fl_flpat_tok_t grp[8];
            fl_flpat_tok_t packed;
            uint32_t ng = 0u, first_act = 0u;
            int found_act = 0;
            p++;
            while (*p != '\0' && *p != ']') {
                fl_flpat_tok_t gt;
                while (fp_is_space(*p)) { p++; }
                if (*p == ']' || *p == '\0') { break; }
                if (*p == '[') { p++; continue; }
                if (!fp_parse_atom(&p, &gt)) { return -1; }
                fp_parse_mods(&p, &gt);
                if (!found_act && !gt.is_rest) { first_act = ng; found_act = 1; }
                if (ng < 8u) { grp[ng++] = gt; }
            }
            if (*p != ']' || ng == 0u) { return -1; }
            p++;
            packed = found_act ? grp[first_act] : grp[0];
            if (found_act && ng > 1u) {
                packed.ratchet = (uint8_t)(ng > 8u ? 8u : ng);
            }
            fp_parse_mods(&p, &packed);
            if (nseq < 64u) { seq[nseq++] = packed; }
            continue;
        }
        if (!fp_parse_atom(&p, &tok)) { return -1; }
        if (*p == '(') {
            int k, n, rot = 0, s;
            p++;
            k = fp_parse_num(&p);
            if (*p != ',') { return -1; }
            p++;
            n = fp_parse_num(&p);
            if (*p == ',') { p++; rot = fp_parse_num(&p); }
            if (*p != ')' || n < 1 || n > 64) { return -1; }
            p++;
            fp_parse_mods(&p, &tok);
            any_euclid = 1;
            if (k < 0) { k = 0; }
            if (k > n) { k = n; }
            for (s = 0; s < n; ++s) {
                uint32_t r = (uint32_t)((rot % n + n) % n);
                if (fl_euclid_hit_canonical((uint32_t)s, (uint32_t)k, (uint32_t)n, r)) {
                    uint32_t dst = (uint32_t)s % target_len;
                    out_steps[dst] = tok;
                    out_steps[dst].is_rest = 0u;
                    hits++;
                }
            }
            continue;
        }
        fp_parse_mods(&p, &tok);
        if (tok.slow_n > 1u && (cycle_idx % tok.slow_n) != 0u) {
            tok.is_rest = 1u;
        }
        if (nseq < 64u) { seq[nseq++] = tok; }
    }

    if (!any_euclid && nseq == 0u) { return -1; }
    if (nseq > 0u) {
        for (i = 0u; i < target_len; ++i) {
            const fl_flpat_tok_t *t = &seq[i % nseq];
            if (!t->is_rest) {
                out_steps[i] = *t;
                hits++;
            }
        }
    }
    if (do_rev && target_len > 1u) {
        for (i = 0u; i < target_len / 2u; ++i) {
            fl_flpat_tok_t tmp = out_steps[i];
            out_steps[i] = out_steps[target_len - 1u - i];
            out_steps[target_len - 1u - i] = tmp;
        }
    }
    return hits;
}

int fl_flpat_compile_to_seq(const char *expr, fl_seq_t *seq, uint32_t track,
                            uint32_t target_len, uint32_t cycle_idx)
{
    static const uint8_t k_drum_midi[8] = { 36u, 38u, 39u, 42u, 46u, 45u, 47u, 50u };
    fl_flpat_tok_t toks[256];
    uint32_t len, i;
    int hits;

    if (expr == NULL || seq == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return -1;
    }
    len = (target_len >= 1u && target_len <= 256u) ? target_len : 16u;
    hits = fl_flpat_compile_ex(expr, len, cycle_idx, toks, 256u);
    if (hits < 0) {
        return -1;
    }
    fl_seq_clear_track(seq, track);
    (void)fl_seq_set_track_length(seq, track, len);
    for (i = 0u; i < len; ++i) {
        if (!toks[i].is_rest) {
            fl_seq_step_t st;
            memset(&st, 0, sizeof(st));
            st.active = 1u;
            st.note = toks[i].is_drum ? k_drum_midi[toks[i].note & 7u] : toks[i].note;
            st.velocity = (i % 4u == 0u) ? 112u : 94u;
            st.gate_pct = 55u;
            st.ratchet = toks[i].ratchet >= 1u ? toks[i].ratchet : 1u;
            st.probability = (float)toks[i].chance * 0.01f;
            (void)fl_seq_set_step(seq, track, i, &st);
        }
    }
    return hits;
}

/* --- Zero-Malloc Recursive-Descent Xenakis Sieve Parser --- */
typedef struct fl_sv_parser {
    const char *s;
    uint32_t    pos;
    uint32_t    n;
    uint8_t     err;
    uint8_t     err_col;
} fl_sv_parser_t;

static void sv_ws(fl_sv_parser_t *p)
{
    while (p->pos < p->n && (p->s[p->pos] == ' ' || p->s[p->pos] == '\t')) {
        p->pos++;
    }
}

static int sv_uint(fl_sv_parser_t *p, uint32_t *out)
{
    uint32_t v = 0u, any = 0u;
    sv_ws(p);
    while (p->pos < p->n && p->s[p->pos] >= '0' && p->s[p->pos] <= '9') {
        v = v * 10u + (uint32_t)(p->s[p->pos] - '0');
        if (v > 256u) {
            p->err = 3u;
            p->err_col = (uint8_t)p->pos;
            return 0;
        }
        p->pos++;
        any = 1u;
    }
    if (!any) {
        p->err = 2u;
        p->err_col = (uint8_t)p->pos;
        return 0;
    }
    *out = v;
    return 1;
}

static int sv_expr(fl_sv_parser_t *p, uint32_t idx, int depth);

static int sv_unary(fl_sv_parser_t *p, uint32_t idx, int depth)
{
    uint32_t m = 0u, r = 0u;
    if (depth > 12 || p->err != 0u) { return 0; }
    sv_ws(p);
    if (p->pos >= p->n) {
        p->err = 2u;
        p->err_col = (uint8_t)p->pos;
        return 0;
    }
    if (p->s[p->pos] == '!') {
        p->pos++;
        return !sv_unary(p, idx, depth + 1);
    }
    if (p->s[p->pos] == '(') {
        int v;
        p->pos++;
        v = sv_expr(p, idx, depth + 1);
        sv_ws(p);
        if (p->pos >= p->n || p->s[p->pos] != ')') {
            p->err = 4u;
            p->err_col = (uint8_t)p->pos;
            return 0;
        }
        p->pos++;
        return v;
    }
    if (!sv_uint(p, &m)) { return 0; }
    if (m == 0u) {
        p->err = 3u;
        p->err_col = (uint8_t)p->pos;
        return 0;
    }
    sv_ws(p);
    if (p->pos >= p->n || p->s[p->pos] != '@') {
        return (idx % m) == 0u;
    }
    p->pos++;
    if (!sv_uint(p, &r)) { return 0; }
    return (idx % m) == (r % m);
}

static int sv_term(fl_sv_parser_t *p, uint32_t idx, int depth)
{
    int acc = sv_unary(p, idx, depth + 1);
    while (p->err == 0u) {
        sv_ws(p);
        if (p->pos < p->n && p->s[p->pos] == '&') {
            int rhs;
            p->pos++;
            rhs = sv_unary(p, idx, depth + 1);
            acc = acc && rhs;
        } else {
            break;
        }
    }
    return acc;
}

static int sv_expr(fl_sv_parser_t *p, uint32_t idx, int depth)
{
    int acc = sv_term(p, idx, depth + 1);
    while (p->err == 0u) {
        sv_ws(p);
        if (p->pos < p->n && p->s[p->pos] == '|') {
            int rhs;
            p->pos++;
            rhs = sv_term(p, idx, depth + 1);
            acc = acc || rhs;
        } else {
            break;
        }
    }
    return acc;
}

uint8_t fl_gedit_eval_sieve(const char *expr, uint32_t len, uint32_t n_steps,
                            uint8_t *out_mask, uint32_t *out_hits, uint8_t *out_err_col)
{
    uint32_t hits = 0u, i;
    if (expr == NULL || len == 0u || out_mask == NULL) {
        if (out_err_col != NULL) { *out_err_col = 0u; }
        return 1u;
    }
    for (i = 0u; i < n_steps; ++i) {
        fl_sv_parser_t p;
        int v;
        p.s = expr; p.pos = 0u; p.n = len; p.err = 0u; p.err_col = 0u;
        v = sv_expr(&p, i, 0);
        if (p.err == 0u) {
            sv_ws(&p);
            if (p.pos < p.n) {
                p.err = 2u;
                p.err_col = (uint8_t)p.pos;
            }
        }
        if (p.err != 0u) {
            if (out_err_col != NULL) { *out_err_col = p.err_col; }
            if (out_hits != NULL) { *out_hits = 0u; }
            return p.err;
        }
        out_mask[i] = v ? 1u : 0u;
        hits += (uint32_t)out_mask[i];
    }
    if (out_hits != NULL) { *out_hits = hits; }
    if (out_err_col != NULL) { *out_err_col = 0u; }
    return 0u;
}

int fl_gedit_parse_ca1d(const char *expr, uint32_t len, uint32_t *out_rule, uint8_t *out_col)
{
    uint32_t pos = 0u, rule = 0u, any = 0u;
    if (expr == NULL || len == 0u) { return 0; }
    while (pos < len && (expr[pos] == ' ' || expr[pos] == 'R' || expr[pos] == 'r')) { pos++; }
    while (pos < len && expr[pos] >= '0' && expr[pos] <= '9') {
        rule = rule * 10u + (uint32_t)(expr[pos] - '0');
        pos++;
        any = 1u;
    }
    if (!any || rule > 255u) {
        if (out_col != NULL) { *out_col = (uint8_t)pos; }
        return 0;
    }
    if (out_rule != NULL) { *out_rule = rule; }
    return 1;
}

int fl_gedit_validate_life2d(const char *expr, uint32_t len)
{
    uint32_t b_ok = 0u, s_ok = 0u, i;
    if (expr == NULL) { return 0; }
    for (i = 0u; i < len; ++i) {
        if (expr[i] == 'B' || expr[i] == 'b') { b_ok = 1u; }
        if (expr[i] == 'S' || expr[i] == 's') { s_ok = 1u; }
    }
    return (b_ok && s_ok) ? 1 : 0;
}

int fl_gedit_validate_lsys(const char *expr, uint32_t len,
                           uint32_t *out_hits, uint8_t *out_bad_col)
{
    uint32_t hits = 0u, i;
    if (expr == NULL) { return 0; }
    for (i = 0u; i < len; ++i) {
        char ch = expr[i];
        if (!(ch == 'F' || ch == 'f' || ch == '+' || ch == '-' || ch == '[' || ch == ']' ||
              ch == ':' || ch == 'A' || ch == 'B' || ch == ' ')) {
            if (out_bad_col != NULL) { *out_bad_col = (uint8_t)i; }
            return 0;
        }
        if (ch == 'F' || ch == 'A' || ch == 'B') { hits++; }
    }
    if (out_hits != NULL) { *out_hits = hits; }
    return 1;
}

uint32_t fl_gedit_parse_form_ext(const char *expr, uint32_t len,
                                 fl_form_token_t *out_tokens, uint32_t max_tokens,
                                 uint8_t *out_form_id)
{
    uint32_t tok = 0u, pos = 0u;
    if (expr == NULL || out_tokens == NULL || max_tokens == 0u) {
        return 0u;
    }
    while (pos < len && tok < max_tokens) {
        fl_form_token_t t;
        memset(&t, 0, sizeof(t));
        t.bars = 4u;
        while (pos < len && (expr[pos] == ' ' || expr[pos] == '\t' || expr[pos] == ',')) {
            pos++;
        }
        if (pos >= len) { break; }
        t.letter = (expr[pos] >= 'a' && expr[pos] <= 'z')
            ? (char)(expr[pos] - 32) : expr[pos];
        if (t.letter < 'A' || t.letter > 'Z') { t.letter = 'A'; }
        pos++;
        if (pos < len && expr[pos] == '\'') {
            t.prime = 1u;
            pos++;
        }
        while (pos < len && expr[pos] != ' ' && expr[pos] != '\t' &&
               expr[pos] != ',' && expr[pos] != ':') {
            pos++;
        }
        if (pos < len && expr[pos] == ':') {
            uint32_t rv = 0u;
            pos++;
            while (pos < len && expr[pos] >= '0' && expr[pos] <= '9') {
                rv = rv * 10u + (uint32_t)(expr[pos] - '0');
                pos++;
            }
            if (rv > 0u) {
                t.bars = (uint8_t)(rv > 64u ? 64u : rv);
            }
        }
        while (pos < len && expr[pos] != ' ' && expr[pos] != '\t' && expr[pos] != ',') {
            pos++;
        }
        out_tokens[tok++] = t;
    }
    if (out_form_id != NULL) {
        *out_form_id = (tok <= 2u) ? 1u
            : (tok >= 3u && out_tokens[0].letter == out_tokens[2].letter) ? 2u : 6u;
    }
    return tok;
}

void fl_gedit_set_nibble(uint8_t *packed, uint32_t idx, uint8_t val)
{
    uint8_t *b;
    uint8_t nib;
    if (packed == NULL) { return; }
    b = &packed[idx >> 1u];
    nib = (uint8_t)(val & 15u);
    if ((idx & 1u) != 0u) {
        *b = (uint8_t)((*b & 0x0Fu) | (nib << 4u));
    } else {
        *b = (uint8_t)((*b & 0xF0u) | nib);
    }
}
