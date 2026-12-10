#include "cas.h"

/* Basic elementary antiderivatives (Note: '_' is minus in PineappleCAS syntax) */
pcas_id_t id_integral[ID_NUM_INTEGRAL] = {
    {"intgrl(X,X)", "X^2/2"},
    {"intgrl(1/X,X)", "ln(abs(X))"},
    {"intgrl(X^_1,X)", "ln(abs(X))"},

    {"intgrl(e^X,X)", "e^X"},
    {"intgrl(ln(X),X)", "X*ln(X)_X"},

    {"intgrl(sin(X),X)", "_cos(X)"},
    {"intgrl(cos(X),X)", "sin(X)"},
    {"intgrl(tan(X),X)", "_ln(abs(cos(X)))"},

    {"intgrl(1/cos(X)^2,X)", "tan(X)"},
    {"intgrl(1/sin(X)^2,X)", "_1/tan(X)"},

    {"intgrl(1/(1+X^2),X)", "atan(X)"},
    {"intgrl(1/sqrt(1_X^2),X)", "asin(X)"},
};

/* Native ln(abs(A)) template for u'/u substitution */
static pcas_id_t id_int_log_sub[1] = {
    {"intgrl(1/A,X)", "ln(abs(A))"}
};

/* Rules requiring constant checks */
pcas_id_t id_int_power_rule = {"intgrl(X^A,X)", "X^(A+1)/(A+1)"};
pcas_id_t id_int_const_mult = {"intgrl(C*A,X)", "C*intgrl(A,X)"};

/* Targeted simplification flag sets (avoid SIMP_ID_ALL's 120+ string rules) */
#define SIMP_FAST_ARITH   (SIMP_NORMALIZE | SIMP_COMMUTATIVE | SIMP_RATIONAL | SIMP_EVAL)
#define SIMP_FAST_ALGEBRA (SIMP_NORMALIZE | SIMP_COMMUTATIVE | SIMP_RATIONAL | SIMP_EVAL | SIMP_LIKE_TERMS)

/* Helper declared in derivative.c */
extern bool is_constant(pcas_ast_t *e, pcas_ast_t *respect_to);

static bool is_minus_one(pcas_ast_t *n) {
    return n != NULL && is_ast_int(n, -1);
}

static bool is_euler_symbol(pcas_ast_t *n) {
    return n != NULL && n->type == NODE_SYMBOL && n->op.symbol == SYM_EULER;
}

/* Native ln(arg) node using SYM_EULER (matches parser.c TOK_LN and export.c OP_LOG; never uses 'e') */
static pcas_ast_t *make_ln_ast(pcas_ast_t *arg) {
    return ast_MakeBinary(OP_LOG, ast_MakeSymbol(SYM_EULER), arg);
}

static bool is_valid_exp_base(pcas_ast_t *base, pcas_ast_t *respect_to) {
    return base != NULL &&
           is_constant(base, respect_to) &&
           !is_ast_int(base, 0) &&
           !is_ast_int(base, 1);
}

static bool has_two_children(pcas_ast_t *e) {
    pcas_ast_t *c0 = opbase(e);
    return c0 != NULL && c0->next != NULL && c0->next->next == NULL;
}

/* Returns true if the AST contains any OP_LOG node */
static bool contains_log(pcas_ast_t *e) {
    pcas_ast_t *c;
    if (e == NULL || e->type != NODE_OPERATOR)
        return false;
    if (optype(e) == OP_LOG)
        return true;
    for (c = opbase(e); c != NULL; c = c->next) {
        if (contains_log(c))
            return true;
    }
    return false;
}

/* Returns true if the AST still contains any OP_INTEGRAL node */
static bool contains_integral(pcas_ast_t *e) {
    pcas_ast_t *c;
    if (e == NULL || e->type != NODE_OPERATOR)
        return false;
    if (optype(e) == OP_INTEGRAL)
        return true;
    for (c = opbase(e); c != NULL; c = c->next) {
        if (contains_integral(c))
            return true;
    }
    return false;
}

/*
 * Safe simplify wrapper:
 * - Guards OP_LOG expressions with SIMP_COMMUTATIVE so simplifier loops never hang.
 * - Uses SIMP_FAST_ALGEBRA (no identity table scans) instead of SIMP_ALL.
 */
static void safe_simplify(pcas_ast_t *e) {
    if (e == NULL)
        return;
    if (contains_log(e))
        simplify(e, SIMP_COMMUTATIVE);
    else
        simplify(e, SIMP_FAST_ALGEBRA);
}

/* Lightweight arithmetic simplify (guards OP_LOG) */
static void fast_arith_simplify(pcas_ast_t *e) {
    if (e == NULL)
        return;
    if (contains_log(e))
        simplify(e, SIMP_COMMUTATIVE);
    else
        simplify(e, SIMP_FAST_ARITH);
}

/*
 * Extracts a numeric rational value from a NODE_NUMBER or normalized OP_DIV(num, den).
 * Returns true and allocates *out on success; returns false otherwise.
 */
static bool extract_rat(pcas_ast_t *e, mp_rat *out) {
    if (e == NULL)
        return false;

    if (e->type == NODE_NUMBER) {
        *out = num_Copy(e->op.num);
        return true;
    }

    if (isoptype(e, OP_DIV)) {
        pcas_ast_t *num = opbase(e);
        pcas_ast_t *den = (num != NULL) ? num->next : NULL;
        if (num != NULL && den != NULL &&
            num->type == NODE_NUMBER && den->type == NODE_NUMBER &&
            mp_rat_compare_zero(den->op.num) != 0) {
            mp_rat r = num_FromInt(1);
            mp_rat_div(num->op.num, den->op.num, r);
            *out = r;
            return true;
        }
    }

    return false;
}

/*
 * Converts a reduced mp_rat into PineappleCAS's normalized AST representation:
 * integer -> NODE_NUMBER, non-integer p/q -> OP_DIV(NODE_NUMBER(p), NODE_NUMBER(q)).
 * Takes ownership of r.
 */
static pcas_ast_t *make_ast_from_rat(mp_rat r) {
    mp_rat_reduce(r);
    if (mp_rat_is_integer(r))
        return ast_MakeNumber(r);

    mp_rat num = num_FromInt(1);
    mp_rat den = num_FromInt(1);
    mp_int_copy(&r->num, &num->num);
    mp_int_copy(&r->den, &den->num);
    num_Cleanup(r);

    return ast_MakeBinary(OP_DIV, ast_MakeNumber(num), ast_MakeNumber(den));
}

/*
 * Builds normalized (r * body) directly without invoking simplify().
 * Takes ownership of both r and body.
 */
static pcas_ast_t *make_scaled_ast(mp_rat r, pcas_ast_t *body) {
    mp_rat_reduce(r);

    if (mp_rat_compare_zero(r) == 0) {
        num_Cleanup(r);
        ast_Cleanup(body);
        return ast_MakeNumber(num_FromInt(0));
    }

    if (mp_rat_is_integer(r)) {
        if (mp_rat_compare_value(r, 1, 1) == 0) {
            num_Cleanup(r);
            return body;
        }
        return ast_MakeBinary(OP_MULT, ast_MakeNumber(r), body);
    }

    mp_rat num = num_FromInt(1);
    mp_rat den = num_FromInt(1);
    mp_int_copy(&r->num, &num->num);
    mp_int_copy(&r->den, &den->num);
    num_Cleanup(r);

    if (mp_rat_compare_value(num, 1, 1) == 0) {
        num_Cleanup(num);
        return ast_MakeBinary(OP_DIV, body, ast_MakeNumber(den));
    }

    return ast_MakeBinary(OP_DIV,
                          ast_MakeBinary(OP_MULT, ast_MakeNumber(num), body),
                          ast_MakeNumber(den));
}

/* Direct mp_rat helper for (n + delta), falling back to lightweight simplify */
static pcas_ast_t *add_int_const(pcas_ast_t *n, mp_small delta) {
    mp_rat r;
    if (extract_rat(n, &r)) {
        mp_rat d = num_FromInt(delta);
        mp_rat_add(r, d, r);
        num_Cleanup(d);
        return make_ast_from_rat(r);
    }

    pcas_ast_t *sum = ast_MakeBinary(OP_ADD, ast_Copy(n), ast_MakeNumber(num_FromInt(delta)));
    simplify(sum, SIMP_COMMUTATIVE | SIMP_EVAL);
    return sum;
}

/* Direct mp_rat helper for (a * k), falling back to lightweight simplify */
static pcas_ast_t *mul_int_const(pcas_ast_t *a, mp_small k) {
    mp_rat r;
    if (extract_rat(a, &r)) {
        mp_rat f = num_FromInt(k);
        mp_rat_mul(r, f, r);
        num_Cleanup(f);
        return make_ast_from_rat(r);
    }

    pcas_ast_t *prod = ast_MakeBinary(OP_MULT, ast_MakeNumber(num_FromInt(k)), ast_Copy(a));
    simplify(prod, SIMP_COMMUTATIVE | SIMP_EVAL);
    return prod;
}

/* Direct mp_rat helper for (a ^ exp) with small positive integer exp */
static pcas_ast_t *pow_small_const(pcas_ast_t *a, mp_small exp) {
    mp_rat r;
    if (extract_rat(a, &r)) {
        mp_rat_expt(r, exp, r);
        return make_ast_from_rat(r);
    }

    pcas_ast_t *p = ast_MakeBinary(OP_POW, ast_Copy(a), ast_MakeNumber(num_FromInt(exp)));
    simplify(p, SIMP_FAST_ARITH);
    return p;
}

/* Direct mp_rat helper for (a + b), taking ownership of a and b */
static pcas_ast_t *add_two_consts_own(pcas_ast_t *a, pcas_ast_t *b) {
    mp_rat ra, rb;
    if (extract_rat(a, &ra)) {
        if (extract_rat(b, &rb)) {
            mp_rat_add(ra, rb, ra);
            num_Cleanup(rb);
            ast_Cleanup(a);
            ast_Cleanup(b);
            return make_ast_from_rat(ra);
        }
        num_Cleanup(ra);
    }

    pcas_ast_t *sum = ast_MakeBinary(OP_ADD, a, b);
    simplify(sum, SIMP_FAST_ARITH);
    return sum;
}

/* Checks if node is ln(x) regardless of how base 'e' is stored internally */
static bool is_ln_of_x(pcas_ast_t *node, pcas_ast_t *respect_to) {
    pcas_ast_t *c0;
    if (node == NULL || !isoptype(node, OP_LOG))
        return false;

    c0 = opbase(node);
    if (c0 == NULL)
        return false;

    if (c0->next != NULL && c0->next->next == NULL)
        return is_euler_symbol(c0) && ast_Compare(c0->next, respect_to);

    if (c0->next == NULL)
        return ast_Compare(c0, respect_to);

    return false;
}

/*
 * If `expr` is of the form `a * x` (where `a` is constant w.r.t. `x`),
 * returns a newly allocated AST for `a`. Otherwise returns NULL.
 */
static pcas_ast_t *get_linear_coeff(pcas_ast_t *expr, pcas_ast_t *x) {
    if (expr == NULL)
        return NULL;
    if (ast_Compare(expr, x))
        return ast_MakeNumber(num_FromInt(1));

    if (isoptype(expr, OP_MULT)) {
        pcas_ast_t *c;
        pcas_ast_t *single_const = NULL;
        unsigned const_count = 0;
        bool found_x = false;

        /* Pre-scan before allocating anything */
        for (c = opbase(expr); c != NULL; c = c->next) {
            if (!found_x && ast_Compare(c, x)) {
                found_x = true;
            } else if (is_constant(c, x)) {
                single_const = c;
                const_count++;
            } else {
                return NULL;
            }
        }

        if (!found_x)
            return NULL;
        if (const_count == 0)
            return ast_MakeNumber(num_FromInt(1));
        if (const_count == 1)
            return ast_Copy(single_const);

        pcas_ast_t *coeff = ast_MakeOperator(OP_MULT);
        for (c = opbase(expr); c != NULL; c = c->next) {
            if (!ast_Compare(c, x))
                ast_ChildAppend(coeff, ast_Copy(c));
        }
        fast_arith_simplify(coeff);
        return coeff;
    }

    return NULL;
}

/* Safe, lightweight derivative for polynomials (never calls derivative.c with NULL) */
static pcas_ast_t *poly_deriv(pcas_ast_t *e, pcas_ast_t *x) {
    if (e == NULL)
        return NULL;

    if (e->type == NODE_NUMBER)
        return ast_MakeNumber(num_FromInt(0));

    if (ast_Compare(e, x))
        return ast_MakeNumber(num_FromInt(1));

    if (e->type == NODE_SYMBOL)
        return ast_MakeNumber(num_FromInt(0));

    switch (optype(e)) {
    case OP_ADD: {
        pcas_ast_t *sum = NULL;
        pcas_ast_t *first = NULL;
        pcas_ast_t *c;

        for (c = opbase(e); c != NULL; c = c->next) {
            pcas_ast_t *dc = poly_deriv(c, x);
            if (dc == NULL) {
                if (first) ast_Cleanup(first);
                if (sum) ast_Cleanup(sum);
                return NULL;
            }
            if (is_ast_int(dc, 0)) {
                ast_Cleanup(dc);
                continue;
            }
            if (first == NULL && sum == NULL) {
                first = dc;
            } else {
                if (sum == NULL) {
                    sum = ast_MakeOperator(OP_ADD);
                    ast_ChildAppend(sum, first);
                    first = NULL;
                }
                ast_ChildAppend(sum, dc);
            }
        }

        if (sum != NULL) {
            simplify(sum, SIMP_COMMUTATIVE | SIMP_EVAL);
            return sum;
        }
        if (first != NULL)
            return first;
        return ast_MakeNumber(num_FromInt(0));
    }

    case OP_MULT: {
        pcas_ast_t *var_node = NULL;
        pcas_ast_t *single_const = NULL;
        unsigned const_count = 0;
        pcas_ast_t *c;

        /* Pre-scan before allocating */
        for (c = opbase(e); c != NULL; c = c->next) {
            if (is_constant(c, x)) {
                single_const = c;
                const_count++;
            } else if (var_node == NULL) {
                var_node = c;
            } else {
                return NULL;
            }
        }

        if (var_node == NULL)
            return ast_MakeNumber(num_FromInt(0));

        pcas_ast_t *dv = poly_deriv(var_node, x);
        if (dv == NULL)
            return NULL;

        if (is_ast_int(dv, 0) || const_count == 0)
            return dv;

        if (const_count == 1) {
            if (is_ast_int(dv, 1)) {
                ast_Cleanup(dv);
                return ast_Copy(single_const);
            }
            pcas_ast_t *prod = ast_MakeBinary(OP_MULT, ast_Copy(single_const), dv);
            simplify(prod, SIMP_COMMUTATIVE | SIMP_EVAL);
            return prod;
        }

        pcas_ast_t *const_part = ast_MakeOperator(OP_MULT);
        for (c = opbase(e); c != NULL; c = c->next) {
            if (c != var_node)
                ast_ChildAppend(const_part, ast_Copy(c));
        }
        if (!is_ast_int(dv, 1))
            ast_ChildAppend(const_part, dv);
        else
            ast_Cleanup(dv);

        simplify(const_part, SIMP_COMMUTATIVE | SIMP_EVAL);
        return const_part;
    }

    case OP_POW: {
        pcas_ast_t *base = opbase(e);
        pcas_ast_t *k = (base != NULL) ? base->next : NULL;
        if (base != NULL && k != NULL &&
            ast_Compare(base, x) && is_constant(k, x)) {
            if (is_ast_int(k, 0))
                return ast_MakeNumber(num_FromInt(0));
            if (is_ast_int(k, 1))
                return ast_MakeNumber(num_FromInt(1));
            if (is_ast_int(k, 2))
                return ast_MakeBinary(OP_MULT, ast_MakeNumber(num_FromInt(2)), ast_Copy(x));

            pcas_ast_t *k_minus_1 = add_int_const(k, -1);
            if (is_ast_int(k_minus_1, 1)) {
                ast_Cleanup(k_minus_1);
                return ast_MakeBinary(OP_MULT, ast_Copy(k), ast_Copy(x));
            }
            return ast_MakeBinary(OP_MULT,
                                  ast_Copy(k),
                                  ast_MakeBinary(OP_POW, ast_Copy(x), k_minus_1));
        }
        break;
    }

    default:
        break;
    }

    if (is_constant(e, x))
        return ast_MakeNumber(num_FromInt(0));

    return NULL;
}

/*
 * Returns simplified (other / du) if constant w.r.t. x, else NULL.
 * Passing other == NULL treats the numerator as implicit 1 (avoids allocation).
 */
static pcas_ast_t *const_ratio(pcas_ast_t *other, pcas_ast_t *du, pcas_ast_t *respect_to) {
    mp_rat r_num, r_den;

    if (du == NULL || is_ast_int(du, 0))
        return NULL;

    /* Fast path 1: implicit numerator 1 */
    if (other == NULL) {
        if (extract_rat(du, &r_den)) {
            if (mp_rat_compare_zero(r_den) == 0) {
                num_Cleanup(r_den);
                return NULL;
            }
            mp_rat_recip(r_den, r_den);
            return make_ast_from_rat(r_den);
        }
        if (is_constant(du, respect_to)) {
            pcas_ast_t *ratio = ast_MakeBinary(OP_DIV, ast_MakeNumber(num_FromInt(1)), ast_Copy(du));
            fast_arith_simplify(ratio);
            return ratio;
        }
        return NULL;
    }

    /* Fast path 2: both operands are numeric constants/fractions */
    if (extract_rat(du, &r_den)) {
        if (mp_rat_compare_zero(r_den) == 0) {
            num_Cleanup(r_den);
            return NULL;
        }
        if (extract_rat(other, &r_num)) {
            mp_rat_div(r_num, r_den, r_num);
            num_Cleanup(r_den);
            return make_ast_from_rat(r_num);
        }
        num_Cleanup(r_den);
        /* If du is a numeric constant and other depends on x, ratio cannot be constant */
        if (!is_constant(other, respect_to))
            return NULL;
    }

    /* Fast path 3: exact match other == du -> ratio is 1 */
    if (ast_Compare(other, du))
        return ast_MakeNumber(num_FromInt(1));

    /* General path: arithmetic simplification without identity tables */
    pcas_ast_t *ratio = ast_MakeBinary(OP_DIV, ast_Copy(other), ast_Copy(du));
    fast_arith_simplify(ratio);

    if (is_constant(ratio, respect_to))
        return ratio;

    /* Only try factoring common constant/polynomial factors when sums are involved */
    if (isoptype(other, OP_ADD) || isoptype(du, OP_ADD)) {
        if (factor(ratio, FAC_SIMPLE_ADDITION_EVALUATEABLE | FAC_SIMPLE_ADDITION_NONEVALUATEABLE)) {
            fast_arith_simplify(ratio);
            if (is_constant(ratio, respect_to))
                return ratio;
        }
    }

    ast_Cleanup(ratio);
    return NULL;
}

/*
 * Cyclic Integration by Parts for e^(a*x) * sin(b*x) and e^(a*x) * cos(b*x):
 *   sin: e^(a*x) * (a*sin(b*x) - b*cos(b*x)) / (a^2 + b^2)
 *   cos: e^(a*x) * (a*cos(b*x) + b*sin(b*x)) / (a^2 + b^2)
 */
static pcas_ast_t *try_ibp_exp_trig(pcas_ast_t *exp_node, pcas_ast_t *trig_node, pcas_ast_t *respect_to) {
    pcas_ast_t *base = opbase(exp_node);
    if (!is_euler_symbol(base))
        return NULL;

    pcas_ast_t *a = get_linear_coeff(base->next, respect_to);
    if (a == NULL)
        return NULL;

    pcas_ast_t *bx = opbase(trig_node);
    pcas_ast_t *b = get_linear_coeff(bx, respect_to);
    if (b == NULL) {
        ast_Cleanup(a);
        return NULL;
    }

    pcas_ast_t *denom = add_two_consts_own(pow_small_const(a, 2), pow_small_const(b, 2));
    pcas_ast_t *inner = ast_MakeOperator(OP_ADD);

    if (optype(trig_node) == OP_SIN) {
        pcas_ast_t *t1 = is_ast_int(a, 1)
            ? ast_MakeUnary(OP_SIN, ast_Copy(bx))
            : ast_MakeBinary(OP_MULT, ast_Copy(a), ast_MakeUnary(OP_SIN, ast_Copy(bx)));

        pcas_ast_t *neg_b = mul_int_const(b, -1);
        pcas_ast_t *t2 = ast_MakeBinary(OP_MULT, neg_b, ast_MakeUnary(OP_COS, ast_Copy(bx)));

        ast_ChildAppend(inner, t1);
        ast_ChildAppend(inner, t2);
    } else {
        pcas_ast_t *t1 = is_ast_int(a, 1)
            ? ast_MakeUnary(OP_COS, ast_Copy(bx))
            : ast_MakeBinary(OP_MULT, ast_Copy(a), ast_MakeUnary(OP_COS, ast_Copy(bx)));

        pcas_ast_t *t2 = is_ast_int(b, 1)
            ? ast_MakeUnary(OP_SIN, ast_Copy(bx))
            : ast_MakeBinary(OP_MULT, ast_Copy(b), ast_MakeUnary(OP_SIN, ast_Copy(bx)));

        ast_ChildAppend(inner, t1);
        ast_ChildAppend(inner, t2);
    }

    ast_Cleanup(a);
    ast_Cleanup(b);

    pcas_ast_t *num = ast_MakeBinary(OP_MULT, ast_Copy(exp_node), inner);
    if (is_ast_int(denom, 1)) {
        ast_Cleanup(denom);
        return num;
    }
    return ast_MakeBinary(OP_DIV, num, denom);
}

/*
 * Integration by Parts for:
 *   x * e^(a*x)    = e^(a*x) * (a*x - 1) / a^2
 *   x^2 * e^(a*x)  = e^(a*x) * (a^2*x^2 - 2*a*x + 2) / a^3
 *   x * sin(a*x)   = sin(a*x)/a^2 - x*cos(a*x)/a
 *   x * cos(a*x)   = cos(a*x)/a^2 + x*sin(a*x)/a
 */
static pcas_ast_t *try_ibp_poly_exp_trig(int deg, pcas_ast_t *func, pcas_ast_t *respect_to) {
    /* Case 1: x * e^(a*x) or x^2 * e^(a*x) */
    if (isoptype(func, OP_POW)) {
        pcas_ast_t *base = opbase(func);
        if (!is_euler_symbol(base))
            return NULL;

        pcas_ast_t *a = get_linear_coeff(base->next, respect_to);
        if (a == NULL)
            return NULL;

        pcas_ast_t *inner = ast_MakeOperator(OP_ADD);
        pcas_ast_t *denom;

        if (deg == 1) {
            pcas_ast_t *ax = is_ast_int(a, 1)
                ? ast_Copy(respect_to)
                : ast_MakeBinary(OP_MULT, ast_Copy(a), ast_Copy(respect_to));
            ast_ChildAppend(inner, ax);
            ast_ChildAppend(inner, ast_MakeNumber(num_FromInt(-1)));
            denom = pow_small_const(a, 2);
        } else {
            pcas_ast_t *a2 = pow_small_const(a, 2);
            pcas_ast_t *x2 = ast_MakeBinary(OP_POW, ast_Copy(respect_to), ast_MakeNumber(num_FromInt(2)));
            pcas_ast_t *t1 = is_ast_int(a2, 1)
                ? (ast_Cleanup(a2), x2)
                : ast_MakeBinary(OP_MULT, a2, x2);

            pcas_ast_t *neg2a = mul_int_const(a, -2);
            pcas_ast_t *t2 = ast_MakeBinary(OP_MULT, neg2a, ast_Copy(respect_to));

            ast_ChildAppend(inner, t1);
            ast_ChildAppend(inner, t2);
            ast_ChildAppend(inner, ast_MakeNumber(num_FromInt(2)));
            denom = pow_small_const(a, 3);
        }

        ast_Cleanup(a);

        pcas_ast_t *num = ast_MakeBinary(OP_MULT, ast_Copy(func), inner);
        if (is_ast_int(denom, 1)) {
            ast_Cleanup(denom);
            return num;
        }
        return ast_MakeBinary(OP_DIV, num, denom);
    }

    /* Case 2: x * sin(a*x) or x * cos(a*x) */
    if (deg == 1 && (isoptype(func, OP_SIN) || isoptype(func, OP_COS))) {
        pcas_ast_t *ax = opbase(func);
        pcas_ast_t *a = get_linear_coeff(ax, respect_to);
        if (a == NULL)
            return NULL;

        pcas_ast_t *a2 = pow_small_const(a, 2);
        pcas_ast_t *res = ast_MakeOperator(OP_ADD);
        bool a_is_one = is_ast_int(a, 1);

        if (optype(func) == OP_SIN) {
            pcas_ast_t *s = ast_MakeUnary(OP_SIN, ast_Copy(ax));
            pcas_ast_t *t1 = is_ast_int(a2, 1) ? (ast_Cleanup(a2), s) : ast_MakeBinary(OP_DIV, s, a2);

            pcas_ast_t *num2 = ast_MakeOperator(OP_MULT);
            ast_ChildAppend(num2, ast_MakeNumber(num_FromInt(-1)));
            ast_ChildAppend(num2, ast_Copy(respect_to));
            ast_ChildAppend(num2, ast_MakeUnary(OP_COS, ast_Copy(ax)));
            pcas_ast_t *t2 = a_is_one ? num2 : ast_MakeBinary(OP_DIV, num2, ast_Copy(a));

            ast_ChildAppend(res, t1);
            ast_ChildAppend(res, t2);
        } else {
            pcas_ast_t *c = ast_MakeUnary(OP_COS, ast_Copy(ax));
            pcas_ast_t *t1 = is_ast_int(a2, 1) ? (ast_Cleanup(a2), c) : ast_MakeBinary(OP_DIV, c, a2);

            pcas_ast_t *num2 = ast_MakeBinary(OP_MULT, ast_Copy(respect_to), ast_MakeUnary(OP_SIN, ast_Copy(ax)));
            pcas_ast_t *t2 = a_is_one ? num2 : ast_MakeBinary(OP_DIV, num2, ast_Copy(a));

            ast_ChildAppend(res, t1);
            ast_ChildAppend(res, t2);
        }

        ast_Cleanup(a);
        return res;
    }

    return NULL;
}

/*
 * Fast Integration by Parts for x^n * ln(x):
 *   n != -1:  x^(n+1)*ln(x)/(n+1) - x^(n+1)/(n+1)^2
 *   n == -1:  (ln(x))^2 / 2
 */
static pcas_ast_t *build_ibp_poly_ln(pcas_ast_t *log_node, pcas_ast_t *n, pcas_ast_t *respect_to) {
    if (is_minus_one(n)) {
        pcas_ast_t *sq = ast_MakeBinary(OP_POW, ast_Copy(log_node), ast_MakeNumber(num_FromInt(2)));
        return ast_MakeBinary(OP_DIV, sq, ast_MakeNumber(num_FromInt(2)));
    }

    pcas_ast_t *n_plus_1 = add_int_const(n, 1);
    pcas_ast_t *n_plus_1_sq = pow_small_const(n_plus_1, 2);

    pcas_ast_t *x_pow = ast_MakeBinary(OP_POW, ast_Copy(respect_to), ast_Copy(n_plus_1));

    pcas_ast_t *num1 = ast_MakeBinary(OP_MULT, ast_Copy(x_pow), ast_Copy(log_node));
    pcas_ast_t *term1 = ast_MakeBinary(OP_DIV, num1, n_plus_1);

    pcas_ast_t *neg_x_pow = ast_MakeBinary(OP_MULT, ast_MakeNumber(num_FromInt(-1)), x_pow);
    pcas_ast_t *term2 = ast_MakeBinary(OP_DIV, neg_x_pow, n_plus_1_sq);

    return ast_MakeBinary(OP_ADD, term1, term2);
}

static pcas_ast_t *try_ibp_poly_ln_pair(pcas_ast_t *log_node, pcas_ast_t *poly_node, pcas_ast_t *respect_to) {
    if (ast_Compare(poly_node, respect_to)) {
        pcas_ast_t *one = ast_MakeNumber(num_FromInt(1));
        pcas_ast_t *res = build_ibp_poly_ln(log_node, one, respect_to);
        ast_Cleanup(one);
        return res;
    }

    if (isoptype(poly_node, OP_POW)) {
        pcas_ast_t *base = opbase(poly_node);
        pcas_ast_t *exp = base->next;
        if (ast_Compare(base, respect_to) && is_constant(exp, respect_to))
            return build_ibp_poly_ln(log_node, exp, respect_to);
    }

    return NULL;
}

/* Unified O(1)-dispatch IBP matcher for 2-factor products f1 * f2 */
static pcas_ast_t *try_ibp_mult(pcas_ast_t *f1, pcas_ast_t *f2, pcas_ast_t *respect_to) {
    /* e^(a*x) * sin/cos(b*x) */
    if (isoptype(f1, OP_POW) && (isoptype(f2, OP_SIN) || isoptype(f2, OP_COS))) {
        pcas_ast_t *res = try_ibp_exp_trig(f1, f2, respect_to);
        if (res != NULL)
            return res;
    } else if (isoptype(f2, OP_POW) && (isoptype(f1, OP_SIN) || isoptype(f1, OP_COS))) {
        pcas_ast_t *res = try_ibp_exp_trig(f2, f1, respect_to);
        if (res != NULL)
            return res;
    }

    /* x * f(x) or x^2 * f(x) */
    if (ast_Compare(f1, respect_to)) {
        pcas_ast_t *res = try_ibp_poly_exp_trig(1, f2, respect_to);
        if (res != NULL)
            return res;
    } else if (ast_Compare(f2, respect_to)) {
        pcas_ast_t *res = try_ibp_poly_exp_trig(1, f1, respect_to);
        if (res != NULL)
            return res;
    } else if (isoptype(f1, OP_POW) && ast_Compare(opbase(f1), respect_to) && is_ast_int(opbase(f1)->next, 2)) {
        pcas_ast_t *res = try_ibp_poly_exp_trig(2, f2, respect_to);
        if (res != NULL)
            return res;
    } else if (isoptype(f2, OP_POW) && ast_Compare(opbase(f2), respect_to) && is_ast_int(opbase(f2)->next, 2)) {
        pcas_ast_t *res = try_ibp_poly_exp_trig(2, f1, respect_to);
        if (res != NULL)
            return res;
    }

    /* x^n * ln(x) */
    if (is_ln_of_x(f1, respect_to))
        return try_ibp_poly_ln_pair(f1, f2, respect_to);
    if (is_ln_of_x(f2, respect_to))
        return try_ibp_poly_ln_pair(f2, f1, respect_to);

    return NULL;
}

/*
 * Squared Trig Rules:
 *   sin(a*x)^2 = x/2 - sin(2*a*x)/(4*a)
 *   cos(a*x)^2 = x/2 + sin(2*a*x)/(4*a)
 *   tan(a*x)^2 = tan(a*x)/a - x
 */
static pcas_ast_t *try_trig_power(pcas_ast_t *base, pcas_ast_t *respect_to) {
    if (!isoptype(base, OP_SIN) && !isoptype(base, OP_COS) && !isoptype(base, OP_TAN))
        return NULL;

    pcas_ast_t *ax = opbase(base);
    pcas_ast_t *a = get_linear_coeff(ax, respect_to);
    if (a == NULL)
        return NULL;

    pcas_ast_t *res = ast_MakeOperator(OP_ADD);
    if (optype(base) == OP_TAN) {
        pcas_ast_t *t = ast_MakeUnary(OP_TAN, ast_Copy(ax));
        pcas_ast_t *t1 = is_ast_int(a, 1) ? t : ast_MakeBinary(OP_DIV, t, ast_Copy(a));
        pcas_ast_t *t2 = ast_MakeBinary(OP_MULT, ast_MakeNumber(num_FromInt(-1)), ast_Copy(respect_to));
        ast_ChildAppend(res, t1);
        ast_ChildAppend(res, t2);
    } else {
        pcas_ast_t *t1 = ast_MakeBinary(OP_DIV, ast_Copy(respect_to), ast_MakeNumber(num_FromInt(2)));

        pcas_ast_t *two_a = mul_int_const(a, 2);
        pcas_ast_t *two_ax = ast_MakeBinary(OP_MULT, two_a, ast_Copy(respect_to));
        pcas_ast_t *four_a = mul_int_const(a, 4);

        pcas_ast_t *sin2 = ast_MakeUnary(OP_SIN, two_ax);
        pcas_ast_t *t2;
        if (optype(base) == OP_SIN) {
            pcas_ast_t *neg = ast_MakeBinary(OP_MULT, ast_MakeNumber(num_FromInt(-1)), sin2);
            t2 = ast_MakeBinary(OP_DIV, neg, four_a);
        } else {
            t2 = ast_MakeBinary(OP_DIV, sin2, four_a);
        }

        ast_ChildAppend(res, t1);
        ast_ChildAppend(res, t2);
    }

    ast_Cleanup(a);
    return res;
}

/* Build temporary product of all children in mult_expr except skip_child.
 * Returns a borrowed pointer (sets *needs_free = false) when mult_expr has 2 children. */
static pcas_ast_t *get_other_factors(pcas_ast_t *mult_expr, pcas_ast_t *skip_child, bool *needs_free) {
    pcas_ast_t *c0 = opbase(mult_expr);
    if (c0->next != NULL && c0->next->next == NULL) {
        *needs_free = false;
        return (c0 == skip_child) ? c0->next : c0;
    }

    pcas_ast_t *other = ast_MakeOperator(OP_MULT);
    pcas_ast_t *o;
    for (o = c0; o != NULL; o = o->next) {
        if (o != skip_child)
            ast_ChildAppend(other, ast_Copy(o));
    }
    *needs_free = true;
    return other;
}

/* U-Substitution for (c * u') * u^n  (other == NULL means implicit 1) */
static pcas_ast_t *try_u_sub_power(pcas_ast_t *u, pcas_ast_t *n, pcas_ast_t *other, pcas_ast_t *respect_to) {
    mp_rat r_coeff, r_np1;

    if (!is_constant(n, respect_to) || is_minus_one(n))
        return NULL;
    if (is_constant(u, respect_to) || ast_Compare(u, respect_to))
        return NULL;

    pcas_ast_t *du = poly_deriv(u, respect_to);
    if (du == NULL)
        return NULL;

    pcas_ast_t *coeff = const_ratio(other, du, respect_to);
    ast_Cleanup(du);

    if (coeff == NULL)
        return NULL;

    pcas_ast_t *n_plus_1 = add_int_const(n, 1);
    pcas_ast_t *new_pow = ast_MakeBinary(OP_POW, ast_Copy(u), ast_Copy(n_plus_1));

    /* Combine (coeff / (n + 1)) directly via mp_rat when both are numeric */
    if (extract_rat(coeff, &r_coeff)) {
        if (extract_rat(n_plus_1, &r_np1)) {
            if (mp_rat_compare_zero(r_np1) != 0) {
                mp_rat_div(r_coeff, r_np1, r_coeff);
                num_Cleanup(r_np1);
                ast_Cleanup(coeff);
                ast_Cleanup(n_plus_1);
                return make_scaled_ast(r_coeff, new_pow);
            }
            num_Cleanup(r_np1);
        }
        num_Cleanup(r_coeff);
    }

    if (is_ast_int(coeff, 1)) {
        ast_Cleanup(coeff);
        return ast_MakeBinary(OP_DIV, new_pow, n_plus_1);
    }

    pcas_ast_t *num = ast_MakeBinary(OP_MULT, coeff, new_pow);
    return ast_MakeBinary(OP_DIV, num, n_plus_1);
}

/* U-Substitution for (c * u') * a^u  AND  (c * u') / a^u  (supports e^u and general constant base a^u; other == NULL means implicit 1) */
static pcas_ast_t *try_u_sub_exp(pcas_ast_t *target, pcas_ast_t *other, bool in_denom, pcas_ast_t *respect_to) {
    mp_rat r_coeff;

    if (!isoptype(target, OP_POW))
        return NULL;

    pcas_ast_t *base = opbase(target);
    pcas_ast_t *exp_node = base->next;
    bool is_euler = is_euler_symbol(base);

    if ((!is_euler && !is_valid_exp_base(base, respect_to)) || is_constant(exp_node, respect_to))
        return NULL;

    pcas_ast_t *u;
    if (in_denom) {
        u = ast_MakeBinary(OP_MULT, ast_MakeNumber(num_FromInt(-1)), ast_Copy(exp_node));
        simplify(u, SIMP_COMMUTATIVE | SIMP_EVAL);
    } else {
        u = ast_Copy(exp_node);
    }

    pcas_ast_t *du = poly_deriv(u, respect_to);
    if (du == NULL) {
        ast_Cleanup(u);
        return NULL;
    }

    pcas_ast_t *coeff = const_ratio(other, du, respect_to);
    ast_Cleanup(du);

    if (coeff == NULL) {
        ast_Cleanup(u);
        return NULL;
    }

    pcas_ast_t *exp_res = ast_MakeBinary(OP_POW, ast_Copy(base), u);
    pcas_ast_t *scaled;
    if (extract_rat(coeff, &r_coeff)) {
        ast_Cleanup(coeff);
        scaled = make_scaled_ast(r_coeff, exp_res);
    } else {
        scaled = ast_MakeBinary(OP_MULT, coeff, exp_res);
    }

    if (is_euler)
        return scaled;

    return ast_MakeBinary(OP_DIV, scaled, make_ln_ast(ast_Copy(base)));
}

/* U-Substitution for (c * u') * sin(u)  AND  (c * u') * cos(u)  (other == NULL means implicit 1) */
static pcas_ast_t *try_u_sub_trig(pcas_ast_t *target, pcas_ast_t *other, pcas_ast_t *respect_to) {
    mp_rat r_coeff;
    pcas_ast_t *u = opbase(target);

    if (is_constant(u, respect_to) || ast_Compare(u, respect_to))
        return NULL;

    pcas_ast_t *du = poly_deriv(u, respect_to);
    if (du == NULL)
        return NULL;

    pcas_ast_t *coeff = const_ratio(other, du, respect_to);
    ast_Cleanup(du);

    if (coeff == NULL)
        return NULL;

    bool is_sin = (optype(target) == OP_SIN);
    pcas_ast_t *trig_res = ast_MakeUnary(is_sin ? OP_COS : OP_SIN, ast_Copy(u));

    if (extract_rat(coeff, &r_coeff)) {
        ast_Cleanup(coeff);
        if (is_sin)
            mp_rat_neg(r_coeff, r_coeff);
        return make_scaled_ast(r_coeff, trig_res);
    }

    if (is_sin) {
        pcas_ast_t *res = ast_MakeOperator(OP_MULT);
        ast_ChildAppend(res, ast_MakeNumber(num_FromInt(-1)));
        ast_ChildAppend(res, coeff);
        ast_ChildAppend(res, trig_res);
        return res;
    }

    return ast_MakeBinary(OP_MULT, coeff, trig_res);
}

/* U-Substitution for (c * u') / u = c * ln(abs(u)) */
static pcas_ast_t *try_u_sub_log(pcas_ast_t *num, pcas_ast_t *den, pcas_ast_t *respect_to) {
    if (is_constant(den, respect_to) || ast_Compare(den, respect_to))
        return NULL;

    pcas_ast_t *du = poly_deriv(den, respect_to);
    if (du == NULL)
        return NULL;

    pcas_ast_t *coeff = const_ratio(num, du, respect_to);
    ast_Cleanup(du);

    if (coeff == NULL)
        return NULL;

    pcas_ast_t *tmp = ast_MakeBinary(OP_INTEGRAL,
                                     ast_MakeBinary(OP_DIV, ast_MakeNumber(num_FromInt(1)), ast_Copy(den)),
                                     ast_Copy(respect_to));

    if (!id_Execute(tmp, &id_int_log_sub[0], false)) {
        ast_Cleanup(tmp);
        ast_Cleanup(coeff);
        return NULL;
    }

    if (is_ast_int(coeff, 1)) {
        ast_Cleanup(coeff);
        return tmp;
    }

    mp_rat r_coeff;
    if (extract_rat(coeff, &r_coeff)) {
        ast_Cleanup(coeff);
        return make_scaled_ast(r_coeff, tmp);
    }

    return ast_MakeBinary(OP_MULT, coeff, tmp);
}

/* Helpers for fast direct elementary matching */
static bool is_x_squared(pcas_ast_t *n, pcas_ast_t *x) {
    return isoptype(n, OP_POW) && ast_Compare(opbase(n), x) && is_ast_int(opbase(n)->next, 2);
}

static bool is_neg_x_squared(pcas_ast_t *n, pcas_ast_t *x) {
    if (!isoptype(n, OP_MULT) || !has_two_children(n))
        return false;
    pcas_ast_t *c0 = opbase(n);
    pcas_ast_t *c1 = c0->next;
    return (is_ast_int(c0, -1) && is_x_squared(c1, x)) ||
           (is_ast_int(c1, -1) && is_x_squared(c0, x));
}

static bool is_one_half(pcas_ast_t *n) {
    if (n->type == NODE_NUMBER)
        return mp_rat_compare_value(n->op.num, 1, 2) == 0;
    if (isoptype(n, OP_DIV)) {
        pcas_ast_t *c0 = opbase(n);
        return is_ast_int(c0, 1) && is_ast_int(c0->next, 2);
    }
    return false;
}

static bool is_one_minus_x_sq(pcas_ast_t *n, pcas_ast_t *x) {
    if (!isoptype(n, OP_ADD) || !has_two_children(n))
        return false;
    pcas_ast_t *c0 = opbase(n);
    pcas_ast_t *c1 = c0->next;
    return (is_ast_int(c0, 1) && is_neg_x_squared(c1, x)) ||
           (is_neg_x_squared(c0, x) && is_ast_int(c1, 1));
}

/*
 * Fast direct C AST matching for all elementary integrals before any id_ExecuteTable fallback.
 * Uses single-rule id_Execute only for rules that must construct a fresh ln(...) node.
 */
static bool try_direct_elementary(pcas_ast_t *e, pcas_ast_t *expr, pcas_ast_t *respect_to) {
    /* intgrl(X, X) = X^2 / 2 */
    if (ast_Compare(expr, respect_to)) {
        pcas_ast_t *sq = ast_MakeBinary(OP_POW, ast_Copy(respect_to), ast_MakeNumber(num_FromInt(2)));
        replace_node(e, ast_MakeBinary(OP_DIV, sq, ast_MakeNumber(num_FromInt(2))));
        return true;
    }

    if (expr->type != NODE_OPERATOR)
        return false;

    switch (optype(expr)) {
    case OP_SIN:
        if (ast_Compare(opbase(expr), respect_to)) {
            replace_node(e, ast_MakeBinary(OP_MULT,
                                           ast_MakeNumber(num_FromInt(-1)),
                                           ast_MakeUnary(OP_COS, ast_Copy(respect_to))));
            return true;
        }
        return false;

    case OP_COS:
        if (ast_Compare(opbase(expr), respect_to)) {
            replace_node(e, ast_MakeUnary(OP_SIN, ast_Copy(respect_to)));
            return true;
        }
        return false;

    case OP_TAN:
        /* Needs a fresh ln(...) node -> invoke only the single tan(X) rule */
        if (ast_Compare(opbase(expr), respect_to))
            return id_Execute(e, &id_integral[7], false);
        return false;

    case OP_LOG:
        /* Copies the already-parsed ln(X) node from the input AST */
        if (is_ln_of_x(expr, respect_to)) {
            pcas_ast_t *t1 = ast_MakeBinary(OP_MULT, ast_Copy(respect_to), ast_Copy(expr));
            pcas_ast_t *t2 = ast_MakeBinary(OP_MULT, ast_MakeNumber(num_FromInt(-1)), ast_Copy(respect_to));
            replace_node(e, ast_MakeBinary(OP_ADD, t1, t2));
            return true;
        }
        return false;

    case OP_POW: {
        pcas_ast_t *base = opbase(expr);
        pcas_ast_t *exp = base->next;

        /* intgrl(e^X, X) = e^X */
        if (is_euler_symbol(base) && ast_Compare(exp, respect_to)) {
            replace_node(e, ast_Copy(expr));
            return true;
        }
        /* intgrl(X^-1, X) = ln(abs(X)) via single native rule */
        if (ast_Compare(base, respect_to) && is_minus_one(exp))
            return id_Execute(e, &id_integral[2], false);
        return false;
    }

    case OP_DIV: {
        pcas_ast_t *num = opbase(expr);
        pcas_ast_t *den = num->next;

        if (!is_ast_int(num, 1))
            return false;

        /* intgrl(1/X, X) = ln(abs(X)) via single native rule */
        if (ast_Compare(den, respect_to))
            return id_Execute(e, &id_integral[1], false);

        if (isoptype(den, OP_POW)) {
            pcas_ast_t *dbase = opbase(den);
            pcas_ast_t *dexp = dbase->next;

            /* intgrl(1/cos(X)^2, X) = tan(X), intgrl(1/sin(X)^2, X) = -1/tan(X) */
            if (is_ast_int(dexp, 2)) {
                if (isoptype(dbase, OP_COS) && ast_Compare(opbase(dbase), respect_to)) {
                    replace_node(e, ast_MakeUnary(OP_TAN, ast_Copy(respect_to)));
                    return true;
                }
                if (isoptype(dbase, OP_SIN) && ast_Compare(opbase(dbase), respect_to)) {
                    replace_node(e, ast_MakeBinary(OP_DIV,
                                                   ast_MakeNumber(num_FromInt(-1)),
                                                   ast_MakeUnary(OP_TAN, ast_Copy(respect_to))));
                    return true;
                }
            }

            /* intgrl(1/(1 - X^2)^(1/2), X) = asin(X) */
            if (is_one_half(dexp) && is_one_minus_x_sq(dbase, respect_to)) {
                replace_node(e, ast_MakeUnary(OP_SIN_INV, ast_Copy(respect_to)));
                return true;
            }
            return false;
        }

        /* intgrl(1/sqrt(1 - X^2), X) = asin(X) if unnormalized OP_ROOT */
        if (isoptype(den, OP_ROOT)) {
            pcas_ast_t *idx = opbase(den);
            if (is_ast_int(idx, 2) && is_one_minus_x_sq(idx->next, respect_to)) {
                replace_node(e, ast_MakeUnary(OP_SIN_INV, ast_Copy(respect_to)));
                return true;
            }
            return false;
        }

        /* intgrl(1/(1 + X^2), X) = atan(X) */
        if (isoptype(den, OP_ADD) && has_two_children(den)) {
            pcas_ast_t *d0 = opbase(den);
            pcas_ast_t *d1 = d0->next;
            if ((is_ast_int(d0, 1) && is_x_squared(d1, respect_to)) ||
                (is_x_squared(d0, respect_to) && is_ast_int(d1, 1))) {
                replace_node(e, ast_MakeUnary(OP_TAN_INV, ast_Copy(respect_to)));
                return true;
            }
        }
        return false;
    }

    default:
        return false;
    }
}

/* Power rule helper: integral(x^n, x) = x^(n+1)/(n+1) for constant n != -1 */
static pcas_ast_t *apply_power_rule(pcas_ast_t *n, pcas_ast_t *respect_to) {
    mp_rat r_np1;
    pcas_ast_t *n_plus_1 = add_int_const(n, 1);
    pcas_ast_t *new_pow = ast_MakeBinary(OP_POW, ast_Copy(respect_to), ast_Copy(n_plus_1));

    if (extract_rat(n_plus_1, &r_np1)) {
        if (mp_rat_compare_zero(r_np1) != 0) {
            mp_rat_recip(r_np1, r_np1);
            ast_Cleanup(n_plus_1);
            return make_scaled_ast(r_np1, new_pow);
        }
        num_Cleanup(r_np1);
    }

    return ast_MakeBinary(OP_DIV, new_pow, n_plus_1);
}

bool eval_integral_nodes(pcas_ast_t *e) {
    pcas_ast_t *expr, *respect_to;
    pcas_ast_t *child;
    bool changed = false;

    if (e == NULL || e->type != NODE_OPERATOR)
        return false;

    for (child = opbase(e); child != NULL; child = child->next)
        changed |= eval_integral_nodes(child);

    if (optype(e) != OP_INTEGRAL)
        return changed;

    expr = opbase(e);
    respect_to = expr->next;

    /* Fast leaf dispatch (avoids copying respect_to or scanning any rules) */
    if (expr->type == NODE_NUMBER) {
        pcas_ast_t *res = is_ast_int(expr, 0)
            ? ast_MakeNumber(num_FromInt(0))
            : (is_ast_int(expr, 1)
                ? ast_Copy(respect_to)
                : ast_MakeBinary(OP_MULT, ast_Copy(expr), ast_Copy(respect_to)));
        replace_node(e, res);
        return true;
    }

    if (expr->type == NODE_SYMBOL) {
        if (ast_Compare(expr, respect_to)) {
            pcas_ast_t *sq = ast_MakeBinary(OP_POW, ast_Copy(respect_to), ast_MakeNumber(num_FromInt(2)));
            replace_node(e, ast_MakeBinary(OP_DIV, sq, ast_MakeNumber(num_FromInt(2))));
        } else {
            replace_node(e, ast_MakeBinary(OP_MULT, ast_Copy(expr), ast_Copy(respect_to)));
        }
        return true;
    }

    /* Copy respect_to now since replace_node(e, ...) will free e's children */
    respect_to = ast_Copy(respect_to);

    /* Normalize unnormalized top-level roots (e.g., sqrt(2X+1) -> (2X+1)^(1/2)) */
    if (optype(expr) == OP_ROOT)
        simplify(expr, SIMP_NORMALIZE);

    /* 0. Fast operator-dispatched IBP, squared trig, elementary, and u-sub BEFORE expanding */
    switch (optype(expr)) {
    case OP_ADD:
        if (is_constant(expr, respect_to)) {
            replace_node(e, ast_MakeBinary(OP_MULT, ast_Copy(expr), ast_Copy(respect_to)));
            ast_Cleanup(respect_to);
            return true;
        } else {
            /* Sum / Linearity Rule immediately (no IBP/u-sub applies to sums) */
            pcas_ast_t *sum = ast_MakeOperator(OP_ADD);
            for (child = opbase(expr); child != NULL; child = child->next) {
                ast_ChildAppend(sum, ast_MakeBinary(OP_INTEGRAL, ast_Copy(child), ast_Copy(respect_to)));
            }
            replace_node(e, sum);
            ast_Cleanup(respect_to);
            return true;
        }

    case OP_MULT: {
        /* 0a. Fast IBP for 2-factor products */
        if (has_two_children(expr)) {
            pcas_ast_t *f1 = opbase(expr);
            pcas_ast_t *ibp = try_ibp_mult(f1, f1->next, respect_to);
            if (ibp != NULL) {
                replace_node(e, ibp);
                ast_Cleanup(respect_to);
                return true;
            }
        }

        /* 0b. Try U-Substitution BEFORE expanding products (bail early before copying siblings) */
        pcas_ast_t *c;
        for (c = opbase(expr); c != NULL; c = c->next) {
            if (c->type != NODE_OPERATOR)
                continue;

            OperatorType cop = optype(c);
            if (cop == OP_POW) {
                pcas_ast_t *cbase = opbase(c);
                pcas_ast_t *cexp = cbase->next;
                bool can_pow = is_constant(cexp, respect_to) && !is_minus_one(cexp) &&
                               !is_constant(cbase, respect_to) && !ast_Compare(cbase, respect_to);
                bool can_exp = (is_euler_symbol(cbase) || is_valid_exp_base(cbase, respect_to)) &&
                               !is_constant(cexp, respect_to);

                if (!can_pow && !can_exp)
                    continue;

                bool needs_free = false;
                pcas_ast_t *other = get_other_factors(expr, c, &needs_free);
                pcas_ast_t *usub = NULL;
                if (can_pow)
                    usub = try_u_sub_power(cbase, cexp, other, respect_to);
                if (usub == NULL && can_exp)
                    usub = try_u_sub_exp(c, other, false, respect_to);
                if (needs_free)
                    ast_Cleanup(other);

                if (usub != NULL) {
                    replace_node(e, usub);
                    ast_Cleanup(respect_to);
                    return true;
                }
            } else if (cop == OP_SIN || cop == OP_COS) {
                pcas_ast_t *u = opbase(c);
                if (is_constant(u, respect_to) || ast_Compare(u, respect_to))
                    continue;

                bool needs_free = false;
                pcas_ast_t *other = get_other_factors(expr, c, &needs_free);
                pcas_ast_t *usub = try_u_sub_trig(c, other, respect_to);
                if (needs_free)
                    ast_Cleanup(other);

                if (usub != NULL) {
                    replace_node(e, usub);
                    ast_Cleanup(respect_to);
                    return true;
                }
            }
        }
        break;
    }

    case OP_DIV: {
        pcas_ast_t *num = opbase(expr);
        pcas_ast_t *den = num->next;

        /* Fast IBP: ln(x) / x = ln(x)^2 / 2 */
        if (is_ln_of_x(num, respect_to) && ast_Compare(den, respect_to)) {
            pcas_ast_t *sq = ast_MakeBinary(OP_POW, ast_Copy(num), ast_MakeNumber(num_FromInt(2)));
            replace_node(e, ast_MakeBinary(OP_DIV, sq, ast_MakeNumber(num_FromInt(2))));
            ast_Cleanup(respect_to);
            return true;
        }

        /* U-sub: (c * u') / e^u  or  (c * u') / u */
        pcas_ast_t *usub = try_u_sub_exp(den, num, true, respect_to);
        if (usub == NULL)
            usub = try_u_sub_log(num, den, respect_to);
        if (usub != NULL) {
            replace_node(e, usub);
            ast_Cleanup(respect_to);
            return true;
        }
        break;
    }

    case OP_POW: {
        pcas_ast_t *base = opbase(expr);
        pcas_ast_t *exp = base->next;

        /* Fast squared trig: sin(ax)^2, cos(ax)^2, tan(ax)^2 */
        if (is_ast_int(exp, 2)) {
            pcas_ast_t *tp = try_trig_power(base, respect_to);
            if (tp != NULL) {
                replace_node(e, tp);
                ast_Cleanup(respect_to);
                return true;
            }
        }

        /* Fast power rule for x^n (n != -1) */
        if (ast_Compare(base, respect_to) && is_constant(exp, respect_to)) {
            if (is_minus_one(exp)) {
                bool ok = id_Execute(e, &id_integral[2], false);
                ast_Cleanup(respect_to);
                return ok;
            }
            replace_node(e, apply_power_rule(exp, respect_to));
            ast_Cleanup(respect_to);
            return true;
        }

        /* Fast e^x or u-sub e^u */
        if (is_euler_symbol(base)) {
            if (ast_Compare(exp, respect_to)) {
                replace_node(e, ast_Copy(expr));
                ast_Cleanup(respect_to);
                return true;
            }
            pcas_ast_t *usub = try_u_sub_exp(expr, NULL, false, respect_to);
            if (usub != NULL) {
                replace_node(e, usub);
                ast_Cleanup(respect_to);
                return true;
            }
        }

        /* Fast general exponential a^x -> a^x / ln(a) and u-sub a^u -> c * a^u / ln(a) */
        if (is_valid_exp_base(base, respect_to) && !is_constant(exp, respect_to)) {
            if (ast_Compare(exp, respect_to)) {
                replace_node(e, ast_MakeBinary(OP_DIV, ast_Copy(expr), make_ln_ast(ast_Copy(base))));
                ast_Cleanup(respect_to);
                return true;
            }
            pcas_ast_t *usub = try_u_sub_exp(expr, NULL, false, respect_to);
            if (usub != NULL) {
                replace_node(e, usub);
                ast_Cleanup(respect_to);
                return true;
            }
        }

        /* Fast u-sub u^n (e.g., (2X+1)^4) with implicit other == 1 */
        pcas_ast_t *usub = try_u_sub_power(base, exp, NULL, respect_to);
        if (usub != NULL) {
            replace_node(e, usub);
            ast_Cleanup(respect_to);
            return true;
        }
        break;
    }

    case OP_SIN:
    case OP_COS:
        if (ast_Compare(opbase(expr), respect_to)) {
            try_direct_elementary(e, expr, respect_to);
            ast_Cleanup(respect_to);
            return true;
        } else {
            pcas_ast_t *usub = try_u_sub_trig(expr, NULL, respect_to);
            if (usub != NULL) {
                replace_node(e, usub);
                ast_Cleanup(respect_to);
                return true;
            }
        }
        break;

    case OP_TAN:
    case OP_LOG:
        if (try_direct_elementary(e, expr, respect_to)) {
            ast_Cleanup(respect_to);
            return true;
        }
        break;

    default:
        break;
    }

    /* Simplify integrand algebraically (e.g., turns 4x√(X^3) -> X^(3/4), X*sqrt(X) -> X^(3/2)) */
    safe_simplify(expr);

    /* Re-check IBP for x^n * ln(x) or ln(x) / x after simplification */
    if (isoptype(expr, OP_MULT) && has_two_children(expr)) {
        pcas_ast_t *f1 = opbase(expr);
        pcas_ast_t *ibp = NULL;
        if (is_ln_of_x(f1, respect_to))
            ibp = try_ibp_poly_ln_pair(f1, f1->next, respect_to);
        else if (is_ln_of_x(f1->next, respect_to))
            ibp = try_ibp_poly_ln_pair(f1->next, f1, respect_to);

        if (ibp != NULL) {
            replace_node(e, ibp);
            ast_Cleanup(respect_to);
            return true;
        }
    } else if (isoptype(expr, OP_DIV)) {
        pcas_ast_t *num = opbase(expr);
        pcas_ast_t *den = num->next;
        if (is_ln_of_x(num, respect_to) && ast_Compare(den, respect_to)) {
            pcas_ast_t *sq = ast_MakeBinary(OP_POW, ast_Copy(num), ast_MakeNumber(num_FromInt(2)));
            replace_node(e, ast_MakeBinary(OP_DIV, sq, ast_MakeNumber(num_FromInt(2))));
            ast_Cleanup(respect_to);
            return true;
        }
    }

    /* 1. Constant Rule: integral(C, x) = C * x */
    if (is_constant(expr, respect_to)) {
        replace_node(e, ast_MakeBinary(OP_MULT, ast_Copy(expr), ast_Copy(respect_to)));
        ast_Cleanup(respect_to);
        return true;
    }

    /* 2. Sum / Linearity Rule: integral(A + B, x) = integral(A, x) + integral(B, x) */
    if (isoptype(expr, OP_ADD)) {
        pcas_ast_t *sum = ast_MakeOperator(OP_ADD);
        for (child = opbase(expr); child != NULL; child = child->next) {
            ast_ChildAppend(sum, ast_MakeBinary(OP_INTEGRAL, ast_Copy(child), ast_Copy(respect_to)));
        }
        replace_node(e, sum);
        ast_Cleanup(respect_to);
        return true;
    }

    /* 3. Constant Multiple & Division Factoring Rules */
    if (isoptype(expr, OP_MULT)) {
        unsigned const_count = 0;
        unsigned var_count = 0;
        bool has_add_child = false;

        /* Pre-scan before allocating */
        for (child = opbase(expr); child != NULL; child = child->next) {
            if (is_constant(child, respect_to))
                const_count++;
            else
                var_count++;
            if (isoptype(child, OP_ADD))
                has_add_child = true;
        }

        if (const_count > 0 && var_count > 0) {
            pcas_ast_t *const_part = ast_MakeOperator(OP_MULT);
            pcas_ast_t *var_part = (var_count == 1) ? NULL : ast_MakeOperator(OP_MULT);

            for (child = opbase(expr); child != NULL; child = child->next) {
                if (is_constant(child, respect_to)) {
                    ast_ChildAppend(const_part, ast_Copy(child));
                } else if (var_count == 1) {
                    var_part = ast_Copy(child);
                } else {
                    ast_ChildAppend(var_part, ast_Copy(child));
                }
            }

            if (var_count > 1)
                fast_arith_simplify(var_part);

            pcas_ast_t *sub_int = ast_MakeBinary(OP_INTEGRAL, var_part, ast_Copy(respect_to));
            ast_ChildAppend(const_part, sub_int);
            simplify(const_part, SIMP_COMMUTATIVE);
            replace_node(e, const_part);
            ast_Cleanup(respect_to);
            return true;
        }

        /* Expand algebraic products like X*(X+1) or (X+1)*(X-1) after IBP/u-sub missed */
        if (has_add_child && !contains_log(expr)) {
            if (expand(expr, EXP_DISTRIB_MULTIPLICATION | EXP_DISTRIB_ADDITION)) {
                safe_simplify(expr);
                if (isoptype(expr, OP_ADD)) {
                    pcas_ast_t *sum = ast_MakeOperator(OP_ADD);
                    for (child = opbase(expr); child != NULL; child = child->next) {
                        ast_ChildAppend(sum, ast_MakeBinary(OP_INTEGRAL, ast_Copy(child), ast_Copy(respect_to)));
                    }
                    replace_node(e, sum);
                    ast_Cleanup(respect_to);
                    return true;
                }
            }
        }
    } else if (isoptype(expr, OP_DIV)) {
        pcas_ast_t *num = opbase(expr);
        pcas_ast_t *den = num->next;

        /* integral(f(x) / C, x) = integral(f(x), x) / C */
        if (is_constant(den, respect_to) && !is_ast_int(den, 1)) {
            pcas_ast_t *sub_int = ast_MakeBinary(OP_INTEGRAL, ast_Copy(num), ast_Copy(respect_to));
            replace_node(e, ast_MakeBinary(OP_DIV, sub_int, ast_Copy(den)));
            ast_Cleanup(respect_to);
            return true;
        }

        /* integral(C / f(x), x) = C * integral(1 / f(x), x) */
        if (is_constant(num, respect_to) && !is_ast_int(num, 1)) {
            pcas_ast_t *recip = ast_MakeBinary(OP_DIV, ast_MakeNumber(num_FromInt(1)), ast_Copy(den));
            pcas_ast_t *sub_int = ast_MakeBinary(OP_INTEGRAL, recip, ast_Copy(respect_to));
            replace_node(e, ast_MakeBinary(OP_MULT, ast_Copy(num), sub_int));
            ast_Cleanup(respect_to);
            return true;
        }

        /* integral((A + B) / D, x) = integral(A/D, x) + integral(B/D, x) */
        if (isoptype(num, OP_ADD)) {
            pcas_ast_t *sum = ast_MakeOperator(OP_ADD);
            for (child = opbase(num); child != NULL; child = child->next) {
                pcas_ast_t *term = ast_MakeBinary(OP_DIV, ast_Copy(child), ast_Copy(den));
                ast_ChildAppend(sum, ast_MakeBinary(OP_INTEGRAL, term, ast_Copy(respect_to)));
            }
            replace_node(e, sum);
            ast_Cleanup(respect_to);
            return true;
        }
    }

    /* 4. Power Rule: integral(x^n, x) = x^(n+1)/(n+1) for integer & fractional constants n != -1 */
    if (isoptype(expr, OP_POW)) {
        pcas_ast_t *base = opbase(expr);
        pcas_ast_t *exp = base->next;
        if (ast_Compare(base, respect_to) &&
            is_constant(exp, respect_to) &&
            !is_minus_one(exp)) {
            replace_node(e, apply_power_rule(exp, respect_to));
            ast_Cleanup(respect_to);
            return true;
        }
    }

    /* 5. Fast Direct Elementary Match (avoids 12-rule id_ExecuteTable scan on misses) */
    if (try_direct_elementary(e, expr, respect_to)) {
        ast_Cleanup(respect_to);
        return true;
    }

    /* 6. General Exponential Rule: integral(a^x, x) = a^x / ln(a) */
    if (isoptype(expr, OP_POW) &&
        is_valid_exp_base(opbase(expr), respect_to) &&
        ast_Compare(opbase(expr)->next, respect_to)) {
        pcas_ast_t *base = opbase(expr);
        replace_node(e, ast_MakeBinary(OP_DIV, ast_Copy(expr), make_ln_ast(ast_Copy(base))));
        ast_Cleanup(respect_to);
        return true;
    }

    ast_Cleanup(respect_to);
    return changed;
}

void integral(pcas_ast_t *e, pcas_ast_t *respect_to) {
    pcas_ast_t *int_node = ast_MakeBinary(OP_INTEGRAL, ast_Copy(e), ast_Copy(respect_to));
    int pass;

    /* Strictly bounded passes with immediate short-circuit once solved */
    for (pass = 0; pass < 4; pass++) {
        if (!eval_integral_nodes(int_node))
            break;
        if (!contains_integral(int_node))
            break;
    }

    /* One final safe simplification pass on the finished antiderivative */
    safe_simplify(int_node);

    /* Append "+ C" only if the integral was evaluated */
    if (!isoptype(int_node, OP_INTEGRAL)) {
        pcas_ast_t *with_c = ast_MakeBinary(OP_ADD, int_node, ast_MakeSymbol('C'));
        replace_node(e, with_c);
    } else {
        replace_node(e, int_node);
    }
}
