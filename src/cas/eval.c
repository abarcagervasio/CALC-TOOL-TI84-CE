#include "cas.h"

static bool eval_commutative(pcas_ast_t *e, unsigned short flags) {
    /*How many numbers were accumulated. If <= 1, nothing changed*/
    unsigned num_changed = false;
    unsigned i;
    mp_rat accumulator;

    if(!(flags & EVAL_COMMUTATIVE))
        return false;

    accumulator = num_FromInt(optype(e) == OP_MULT ? 1 : 0);

    for(i = 0; i < ast_ChildLength(e); i++) {
        pcas_ast_t *child = ast_ChildGet(e, i);

        if(child->type == NODE_NUMBER) {
            if(optype(e) == OP_MULT)
                mp_rat_mul(accumulator, child->op.num, accumulator);
            else
                mp_rat_add(accumulator, child->op.num, accumulator);

            ast_Cleanup(ast_ChildRemoveIndex(e, i));
            i--;
            num_changed++;
        } else if(isoptype(e, OP_ADD) && isoptype(child, OP_DIV)) {

            pcas_ast_t *c_num, *c_den;

            c_num = ast_ChildGet(child, 0);
            c_den = ast_ChildGet(child, 1);

            if(c_num->type == NODE_NUMBER && c_den->type == NODE_NUMBER) {
                mp_int a, b, c, d;
                mp_int first, second, num, den;

                /*a/b + c/d = (ad + bc)/(bd)*/

                a = &accumulator->num;
                b = &accumulator->den;
                c = &c_num->op.num->num;
                d = &c_den->op.num->num;

                first = mp_int_alloc();
                mp_int_init(first);

                mp_int_mul(a, d, first);

                second = mp_int_alloc();
                mp_int_init(second);

                mp_int_mul(b, c, second);

                num = mp_int_alloc();
                mp_int_init(num);
                mp_int_add(first, second, num);

                den = mp_int_alloc();
                mp_int_init(den);

                mp_int_mul(b, d, den);

                mp_int_copy(num, a);
                mp_int_copy(den, b);

                mp_int_free(first);
                mp_int_free(second);
                mp_int_free(num);
                mp_int_free(den);

                ast_Cleanup(ast_ChildRemoveIndex(e, i));

                i--;
                num_changed++;
            }
        }
    }

    /*If all children nodes were numbers or if multiplied by -*/
    if(ast_ChildLength(e) == 0
        || (optype(e) == OP_MULT && mp_rat_compare_zero(accumulator) == 0)) {
        replace_node(e, ast_MakeNumber(accumulator));
        return true;
    }
    /*Do not append accumulator if multiplying by 1 or adding 0*/
    else if(!((optype(e) == OP_ADD && mp_rat_compare_zero(accumulator) == 0)
        || (optype(e) == OP_MULT && mp_rat_compare_value(accumulator, 1, 1) == 0))) {
        ast_ChildInsert(e, ast_MakeNumber(accumulator), 0);
    }
    else
        num_Cleanup(accumulator);

    return num_changed > 1;
}

static bool eval_div(pcas_ast_t *e, unsigned short flags);

static bool eval_div_mult(pcas_ast_t *num, pcas_ast_t *den, unsigned short flags) {

    pcas_ast_t *temp_num, *temp_den, *temp_div;

    bool changed = false;
    bool div_changed = false;

    if(isoptype(num, OP_MULT)) {
        unsigned i = 0;

        for(i = 0; i < ast_ChildLength(num); i++) {

            temp_num = ast_ChildGet(num, i);

            if(isoptype(den, OP_MULT)) {
                unsigned j;

                for(j = 0; j < ast_ChildLength(den); j++) {
                    temp_den = ast_ChildGet(den, j);

                    temp_div = ast_MakeBinary(OP_DIV, ast_Copy(temp_num), ast_Copy(temp_den));

                    div_changed = eval_div(temp_div, flags);

                    if(div_changed) {
                        ast_Cleanup(ast_ChildRemoveIndex(num, i));
                        ast_Cleanup(ast_ChildRemoveIndex(den, j));

                        ast_ChildAppend(num, temp_div);

                        changed = true;

                        j--;
                        break;
                    } else {
                        ast_Cleanup(temp_div);
                    }

                }
            } else {
                temp_den = den;

                temp_div = ast_MakeBinary(OP_DIV, ast_Copy(temp_num), ast_Copy(temp_den));

                div_changed = eval_div(temp_div, flags);

                if(div_changed) {
                    ast_Cleanup(ast_ChildRemoveIndex(num, i));
                    replace_node(den, ast_MakeNumber(num_FromInt(1)));

                    ast_ChildAppend(num, temp_div);

                    changed = true;
                } else {
                    ast_Cleanup(temp_div);
                }

            }
        }

    } else if(isoptype(den, OP_MULT)) {
        unsigned j;

        temp_num = num;

        for(j = 0; j < ast_ChildLength(den); j++) {
            temp_den = ast_ChildGet(den, j);

            temp_div = ast_MakeBinary(OP_DIV, ast_Copy(temp_num), ast_Copy(temp_den));

            div_changed = eval_div(temp_div, flags);

            if(div_changed) {

                replace_node(num, temp_div);
                ast_Cleanup(ast_ChildRemoveIndex(den, j));

                changed = true;

                j--;
                break;
            } else {
                ast_Cleanup(temp_div);
            }
        }

    }

    return changed;
}

/* Helper: extract numeric rational from NODE_NUMBER or OP_DIV(num, den) */
static bool eval_extract_rat(pcas_ast_t *n, mp_rat *out) {
    if(n->type == NODE_NUMBER) {
        *out = num_Copy(n->op.num);
        return true;
    }
    if(isoptype(n, OP_DIV)) {
        pcas_ast_t *a = ast_ChildGet(n, 0);
        pcas_ast_t *b = ast_ChildGet(n, 1);
        if(a != NULL && b != NULL && a->type == NODE_NUMBER && b->type == NODE_NUMBER &&
           mp_rat_compare_zero(b->op.num) != 0) {
            mp_rat r = num_FromInt(1);
            mp_rat_div(a->op.num, b->op.num, r);
            *out = r;
            return true;
        }
    }
    return false;
}

/* Helper: parse a single polynomial term into (symbol, degree 0..4, rational coeff) */
static bool eval_extract_monomial(pcas_ast_t *term, Symbol *var_sym, bool *has_var, int *deg_out, mp_rat *coeff_out) {
    mp_rat r;

    if(eval_extract_rat(term, &r)) {
        *deg_out = 0;
        *coeff_out = r;
        return true;
    }

    if(term->type == NODE_SYMBOL && term->op.symbol < SYM_IMAG) {
        if(*has_var && *var_sym != term->op.symbol)
            return false;
        *var_sym = term->op.symbol;
        *has_var = true;
        *deg_out = 1;
        *coeff_out = num_FromInt(1);
        return true;
    }

    if(isoptype(term, OP_POW)) {
        pcas_ast_t *base = ast_ChildGet(term, 0);
        pcas_ast_t *exp = ast_ChildGet(term, 1);
        mp_small k, d;
        if(base != NULL && exp != NULL &&
           base->type == NODE_SYMBOL && base->op.symbol < SYM_IMAG &&
           exp->type == NODE_NUMBER && mp_rat_is_integer(exp->op.num) &&
           mp_rat_to_ints(exp->op.num, &k, &d) == MP_OK && d == 1 && k >= 0 && k <= 4) {
            if(k > 0) {
                if(*has_var && *var_sym != base->op.symbol)
                    return false;
                *var_sym = base->op.symbol;
                *has_var = true;
            }
            *deg_out = (int)k;
            *coeff_out = num_FromInt(1);
            return true;
        }
        return false;
    }

    if(isoptype(term, OP_MULT)) {
        pcas_ast_t *c;
        mp_rat acc = num_FromInt(1);
        int deg = 0;

        for(c = opbase(term); c != NULL; c = c->next) {
            if(eval_extract_rat(c, &r)) {
                mp_rat_mul(acc, r, acc);
                num_Cleanup(r);
            } else if(c->type == NODE_SYMBOL && c->op.symbol < SYM_IMAG) {
                if(*has_var && *var_sym != c->op.symbol) {
                    num_Cleanup(acc);
                    return false;
                }
                *var_sym = c->op.symbol;
                *has_var = true;
                deg += 1;
            } else if(isoptype(c, OP_POW)) {
                pcas_ast_t *base = ast_ChildGet(c, 0);
                pcas_ast_t *exp = ast_ChildGet(c, 1);
                mp_small k, d;
                if(base != NULL && exp != NULL &&
                   base->type == NODE_SYMBOL && base->op.symbol < SYM_IMAG &&
                   exp->type == NODE_NUMBER && mp_rat_is_integer(exp->op.num) &&
                   mp_rat_to_ints(exp->op.num, &k, &d) == MP_OK && d == 1 && k >= 0 && k <= 4) {
                    if(k > 0) {
                        if(*has_var && *var_sym != base->op.symbol) {
                            num_Cleanup(acc);
                            return false;
                        }
                        *var_sym = base->op.symbol;
                        *has_var = true;
                        deg += (int)k;
                    }
                } else {
                    num_Cleanup(acc);
                    return false;
                }
            } else {
                num_Cleanup(acc);
                return false;
            }

            if(deg > 4) {
                num_Cleanup(acc);
                return false;
            }
        }

        *deg_out = deg;
        *coeff_out = acc;
        return true;
    }

    return false;
}

/* Cancels exact linear factors from polynomial quotients, e.g. (X^2-9)/(X-3) -> X+3 */
static bool eval_div_poly_linear(pcas_ast_t *e, pcas_ast_t *num, pcas_ast_t *den) {
    pcas_ast_t *d0, *d1, *c;
    Symbol var_sym = SYM_INVALID;
    bool has_var = false;
    mp_rat p = NULL, q = NULL;
    mp_rat coeffs[5] = {NULL, NULL, NULL, NULL, NULL};
    mp_rat quot[5] = {NULL, NULL, NULL, NULL, NULL};
    mp_rat root = NULL, rem = NULL;
    int deg = -1, k;
    bool ok = true;

    if(!isoptype(num, OP_ADD) || !isoptype(den, OP_ADD))
        return false;

    d0 = opbase(den);
    if(d0 == NULL || d0->next == NULL || d0->next->next != NULL)
        return false;
    d1 = d0->next;

    p = num_FromInt(0);
    q = num_FromInt(0);

    for(k = 0; k < 2; k++) {
        pcas_ast_t *dt = (k == 0) ? d0 : d1;
        int td = 0;
        mp_rat tc = NULL;
        if(!eval_extract_monomial(dt, &var_sym, &has_var, &td, &tc) || td > 1) {
            if(tc) num_Cleanup(tc);
            ok = false;
            break;
        }
        if(td == 1)
            mp_rat_add(p, tc, p);
        else
            mp_rat_add(q, tc, q);
        num_Cleanup(tc);
    }

    if(!ok || !has_var || mp_rat_compare_zero(p) == 0 || mp_rat_compare_zero(q) == 0) {
        num_Cleanup(p);
        num_Cleanup(q);
        return false;
    }

    for(k = 0; k < 5; k++)
        coeffs[k] = num_FromInt(0);

    for(c = opbase(num); c != NULL; c = c->next) {
        int td = 0;
        mp_rat tc = NULL;
        if(!eval_extract_monomial(c, &var_sym, &has_var, &td, &tc)) {
            if(tc) num_Cleanup(tc);
            ok = false;
            break;
        }
        mp_rat_add(coeffs[td], tc, coeffs[td]);
        num_Cleanup(tc);
    }

    if(ok) {
        for(k = 4; k >= 0; k--) {
            if(mp_rat_compare_zero(coeffs[k]) != 0) {
                deg = k;
                break;
            }
        }
    }

    if(!ok || deg < 1) {
        for(k = 0; k < 5; k++) num_Cleanup(coeffs[k]);
        num_Cleanup(p);
        num_Cleanup(q);
        return false;
    }

    /* Synthetic division by root = -q / p */
    root = num_FromInt(1);
    mp_rat_div(q, p, root);
    mp_rat_neg(root, root);

    rem = num_Copy(coeffs[deg]);
    for(k = deg - 1; k >= 0; k--) {
        quot[k] = num_Copy(rem);
        mp_rat_mul(rem, root, rem);
        mp_rat_add(rem, coeffs[k], rem);
    }

    if(mp_rat_compare_zero(rem) == 0) {
        pcas_ast_t *sum = ast_MakeOperator(OP_ADD);

        for(k = deg - 1; k >= 0; k--) {
            mp_rat_div(quot[k], p, quot[k]);
            mp_rat_reduce(quot[k]);
            if(mp_rat_compare_zero(quot[k]) == 0)
                continue;

            pcas_ast_t *coeff_node;
            if(mp_rat_is_integer(quot[k])) {
                coeff_node = ast_MakeNumber(num_Copy(quot[k]));
            } else {
                mp_rat cn = num_FromInt(1);
                mp_rat cd = num_FromInt(1);
                mp_int_copy(&quot[k]->num, &cn->num);
                mp_int_copy(&quot[k]->den, &cd->num);
                coeff_node = ast_MakeBinary(OP_DIV, ast_MakeNumber(cn), ast_MakeNumber(cd));
            }

            if(k == 0) {
                ast_ChildAppend(sum, coeff_node);
            } else {
                pcas_ast_t *vpart = (k == 1)
                    ? ast_MakeSymbol((char)var_sym)
                    : ast_MakeBinary(OP_POW, ast_MakeSymbol((char)var_sym), ast_MakeNumber(num_FromInt(k)));
                if(is_ast_int(coeff_node, 1)) {
                    ast_Cleanup(coeff_node);
                    ast_ChildAppend(sum, vpart);
                } else {
                    ast_ChildAppend(sum, ast_MakeBinary(OP_MULT, coeff_node, vpart));
                }
            }
        }

        if(opbase(sum) == NULL) {
            ast_Cleanup(sum);
            replace_node(e, ast_MakeNumber(num_FromInt(0)));
        } else if(opbase(sum)->next == NULL) {
            replace_node(e, ast_ChildRemoveIndex(sum, 0));
            ast_Cleanup(sum);
        } else {
            replace_node(e, sum);
        }

        for(k = 0; k < 5; k++) {
            num_Cleanup(coeffs[k]);
            if(quot[k]) num_Cleanup(quot[k]);
        }
        num_Cleanup(root);
        num_Cleanup(rem);
        num_Cleanup(p);
        num_Cleanup(q);
        return true;
    }

    for(k = 0; k < 5; k++) {
        num_Cleanup(coeffs[k]);
        if(quot[k]) num_Cleanup(quot[k]);
    }
    num_Cleanup(root);
    num_Cleanup(rem);
    num_Cleanup(p);
    num_Cleanup(q);
    return false;
}

static bool eval_div(pcas_ast_t *e, unsigned short flags) {
    pcas_ast_t *num, *den;

    bool changed = false;

    num = ast_ChildGet(e, 0);
    den = ast_ChildGet(e, 1);

    if(flags & EVAL_BASIC_IDENTITIES) {

        if(is_negative_for_sure(num) && is_negative_for_sure(den)) {
            pcas_ast_t *new_div;

            absolute_val(num);
            absolute_val(den);

            new_div = ast_MakeBinary(OP_DIV, ast_Copy(num), ast_Copy(den));

            eval_div(new_div, flags);
            replace_node(e, new_div);

            return true;
        }

        /*If numerator and denominator are equal, replace node with "1"*/
        if(ast_Compare(num, den)) {
            replace_node(e, ast_MakeNumber(num_FromInt(1)));
            return true;
        }

        if(num->type == NODE_NUMBER && mp_rat_compare_zero(num->op.num) == 0) {
            replace_node(e, ast_MakeNumber(num_FromInt(0)));
            return true;
        }

        if(den->type == NODE_NUMBER && mp_rat_compare_value(den->op.num, 1, 1) == 0) {
            replace_node(e, num);
            return true;
        }
    }

    if(!(flags & EVAL_DIVISION))
        return false;

    if(isoptype(num, OP_POW)) {
        pcas_ast_t *base1, *power1;

        base1 = ast_ChildGet(num, 0);
        power1 = ast_ChildGet(num, 1);

        if(isoptype(den, OP_POW)) {
            pcas_ast_t *base2, *power2;

            base2 = ast_ChildGet(den, 0);
            power2 = ast_ChildGet(den, 1);

            if(ast_Compare(base1, base2)) {
                /*Subtract powers*/
                replace_node(power1, ast_MakeBinary(OP_ADD,
                                                    ast_Copy(power1),
                                                    ast_MakeBinary(OP_MULT,
                                                                    ast_MakeNumber(num_FromInt(-1)),
                                                                    ast_Copy(power2))));
                replace_node(den, ast_MakeNumber(num_FromInt(1)));
                return true;
            }

        } else if(ast_Compare(base1, den)) {
            /*Subtract powers*/
            replace_node(power1, ast_MakeBinary(OP_ADD,
                                                ast_MakeNumber(num_FromInt(-1)),
                                                ast_Copy(power1)));
            replace_node(den, ast_MakeNumber(num_FromInt(1)));

            return true;
        }
    } else if(isoptype(den, OP_POW) && ast_Compare(num, ast_ChildGet(den, 0))) {
        /*Subtract powers*/
        pcas_ast_t *power2 = ast_ChildGet(den, 1);

        replace_node(power2, ast_MakeBinary(OP_ADD,
                                                ast_MakeNumber(num_FromInt(-1)),
                                                ast_Copy(power2)));
        replace_node(num, ast_MakeNumber(num_FromInt(1)));

        return true;
    }

    if(eval_div_mult(num, den, flags))
        return true;

    if(eval_div_poly_linear(e, num, den))
        return true;

    if(num->type != NODE_NUMBER || den->type != NODE_NUMBER)
        return false;

    /*Simplify fractions using GCD*/
    if(mp_rat_is_integer(num->op.num) && mp_rat_is_integer(den->op.num)) {
        mpz_t gcd;
        mp_int a = &num->op.num->num, b = &den->op.num->num;

        /*TODO: check for division by zero?*/

        mp_int_init(&gcd);
        mp_int_gcd(a, b, &gcd);

        if(mp_int_compare_value(&gcd, 1) != 0) {
            mp_int_div(a, &gcd, a, NULL);
            mp_int_div(b, &gcd, b, NULL);
            changed = true;
        }

        mp_int_clear(&gcd);
    }

    return changed; 
}

#define power_in_small_range(a, b) (mp_rat_compare_value((a)->op.num, -1, 1) == 0 || (mp_rat_compare_value((a)->op.num, 10, 1) <= 0 && mp_rat_compare_value((b)->op.num, 10, 1) <= 0))

static bool eval_pow(pcas_ast_t *e, unsigned short flags) {
    /*a^b*/
    pcas_ast_t *a, *b;
    bool changed = false;

    a = ast_ChildGet(e, 0);
    b = ast_ChildGet(e, 1);

    if (!a || !b) {
        return false;
    }

    if(flags & EVAL_BASIC_IDENTITIES) {
        /*If a == 0*/
        if(is_ast_int(a, 0)) {
            /*If b != 0, e = 0*/
            if(!is_ast_int(b, 0)) {
                replace_node(e, ast_MakeNumber(num_FromInt(0)));
                return true;
            }
        }

        /*b == 0*/
        else if(is_ast_int(b, 0)) {
            /*If a != 0, e = 1*/
            if(!is_ast_int(a, 0)) {
                replace_node(e, ast_MakeNumber(num_FromInt(1)));
                return true;
            }
        }

        /*a == 1*/
        else if(is_ast_int(a, 1)) {
            replace_node(e, a);
            return true;
        }

        /*b == 1*/
        else if(is_ast_int(b, 1)) {
            replace_node(e, a);
            return true;
        }

        /*(A^B)^C = A^(BC)*/
        if(isoptype(a, OP_POW)) {
            replace_node(e, ast_MakeBinary(OP_POW,
                                            ast_Copy(ast_ChildGet(a, 0)),
                                            ast_MakeBinary(OP_MULT,
                                                ast_Copy(ast_ChildGet(a, 1)),
                                                ast_Copy(b)
                                                )
                                            ));
            return true;
        }

        /*A^(-B) = 1/(A^B) */
        if(is_negative_for_sure(b)) {
            absolute_val(b);
            replace_node(e, ast_MakeBinary(OP_DIV,
                                ast_MakeNumber(num_FromInt(1)),
                                ast_Copy(e)
                            ));
            return true;
        }
    }

    /*Evaluate a^b if a and b are integers*/
    if(a->type == NODE_NUMBER && b->type == NODE_NUMBER) {

        if(mp_rat_is_integer(a->op.num) && mp_rat_is_integer(b->op.num)
            && mp_rat_compare_zero(b->op.num) > 0) {

            if(flags & EVAL_POWERS_FULL ||
                (flags & EVAL_POWERS_SMALL && power_in_small_range(a, b))) {
                mp_rat result;

                result = num_FromInt(1);

                mp_int_expt_full(&a->op.num->num, &b->op.num->num, &result->num);

                replace_node(e, ast_MakeNumber(result));

                return true;
            }

        }

    }
    /*Evaluate i^b if b is an integer*/
    else if((flags & EVAL_POWERS_SMALL || flags & EVAL_POWERS_FULL) && a->type == NODE_SYMBOL && a->op.symbol == SYM_IMAG && b->type == NODE_NUMBER) {
        if(mp_rat_is_integer(b->op.num) && mp_rat_compare_zero(b->op.num) > 0) {
            mp_small remainder;

            mp_int_mod_value(&b->op.num->num, 4, &remainder);

            if(remainder == 0) {
                replace_node(e, ast_MakeNumber(num_FromInt(1)));
            } else if(remainder == 1) {
                replace_node(e, ast_MakeSymbol(SYM_IMAG));
            } else if(remainder == 2) {
                replace_node(e, ast_MakeNumber(num_FromInt(-1)));                
            } else if(remainder == 3) {
                replace_node(e, ast_MakeBinary(OP_MULT, ast_MakeNumber(num_FromInt(-1)), ast_MakeSymbol(SYM_IMAG)));
            }

            return true;
        }
    }

    /*Do roots*/
    if((flags & EVAL_POWERS_SMALL || flags & EVAL_POWERS_FULL) && a->type == NODE_NUMBER && b->type == NODE_OPERATOR && optype(b) == OP_DIV && is_ast_int(ast_ChildGet(b, 0), 1) && ast_ChildGet(b, 1)->type == NODE_NUMBER) {
        /*a root of b*/
        pcas_ast_t *temp = b;
        b = a;
        a = ast_ChildGet(temp, 1);

        if(mp_rat_is_integer(a->op.num) && mp_rat_is_integer(b->op.num) && mp_rat_compare_zero(b->op.num) > 0) {
            mp_int answer, check;
            mp_small small;
            /*Set answer = small root of a*/
            answer = mp_int_alloc();
            mp_int_init(answer);

            mp_int_to_int(&a->op.num->num, &small);

            mp_int_root(&b->op.num->num, small, answer);

            /*Check if answer ^ small == b*/
            check = mp_int_alloc();
            mp_int_init(check);

            mp_int_expt(answer, small, check);

            if(mp_int_compare(check, &b->op.num->num) == 0) {
                /*Then this was successful*/
                mp_rat ret = num_FromInt(1);
                mp_int_copy(answer, &ret->num);

                replace_node(e, ast_MakeNumber(ret));

                changed = true;
            }

            mp_int_free(check);
            mp_int_free(answer);

        }
    }

    return changed;
}

static bool eval_int(pcas_ast_t *e, unsigned short flags) {
    bool changed = false;
    mp_rat res;
    pcas_ast_t *a;
    mp_int remainder;

    if(!(flags & EVAL_INT))
        return false;

    a = ast_ChildGet(e, 0);

    remainder = mp_int_alloc();
    mp_int_init(remainder);

    if(a->type == NODE_NUMBER) {

        res = num_FromInt(1);

        mp_int_div(&a->op.num->num, &a->op.num->den, &res->num, remainder);

        if(mp_int_compare_zero(remainder) != 0 && mp_int_compare_zero(&res->num) < 0)
            mp_int_sub_value(&res->num, 1, &res->num);

        replace_node(e, ast_MakeNumber(res));

        changed = true;
    } else if(isoptype(a, OP_DIV)) {
        pcas_ast_t *num, *den;

        num = ast_ChildGet(a, 0);
        den = ast_ChildGet(a, 1);

        if(num->type == NODE_NUMBER && den->type == NODE_NUMBER) {
            res = num_FromInt(1);

            /*That is a lot of num lol*/
            mp_int_div(&num->op.num->num, &den->op.num->num, &res->num, remainder);

            if(mp_int_compare_zero(remainder) != 0 && mp_int_compare_zero(&res->num) < 0)
                mp_int_sub_value(&res->num, 1, &res->num);

            replace_node(e, ast_MakeNumber(res));

            changed = true;
        }
    }

    mp_int_free(remainder);

    return changed;
}

static bool eval_abs(pcas_ast_t *e, unsigned short flags) {
    bool changed = false;
    pcas_ast_t *a = ast_ChildGet(e, 0);

    if(!(flags & EVAL_ABS))
        return false;

    changed = absolute_val(a) || a->type == NODE_NUMBER;

    if(changed)
        replace_node(e, a);

    return changed;
}

static bool eval_log(pcas_ast_t *e, unsigned short flags) {
    pcas_ast_t *base, *val;

    base = ast_ChildGet(e, 0);
    val = ast_ChildGet(e, 1);

    if(flags & EVAL_BASIC_IDENTITIES) {
        /*log(1) = 0*/
        if(is_ast_int(val, 1)) {
            replace_node(e, ast_MakeNumber(num_FromInt(0)));
            return true;
        }

        /*log_b(b) = 1 (e.g. ln(e) = 1 -> ln(e^(3X)) = 3X)*/
        if(ast_Compare(base, val)) {
            replace_node(e, ast_MakeNumber(num_FromInt(1)));
            return true;
        }

        /*This is hardcoded here because we want this to happen before
        powers are evaluated*/
        /*log(A^B)=Blog(A)*/

        if(isoptype(val, OP_POW)) {
            pcas_ast_t *power_base, *power_exponent;

            power_base = ast_ChildGet(val, 0);
            power_exponent = ast_ChildGet(val, 1);

            replace_node(e, ast_MakeBinary(OP_MULT,
                                ast_Copy(power_exponent),
                                ast_MakeBinary(OP_LOG,
                                    ast_Copy(base),
                                    ast_Copy(power_base)
                                )
                            ));
            return true;

        }
    }

    /*Todo evaluate log constants*/

    return false;
}

#define factorial_in_small_range(a) (mp_rat_compare_value((a)->op.num, 10, 1) <= 0)

static bool eval_factorial(pcas_ast_t *e, unsigned short flags) {

    pcas_ast_t *a = ast_ChildGet(e, 0);

    if(a->type == NODE_NUMBER) {

        if(flags & EVAL_BASIC_IDENTITIES) {
            /*0! = 1*/
            if(mp_rat_compare_zero(a->op.num) == 0) {
                replace_node(e, ast_MakeNumber(num_FromInt(1)));
                return true;
            }
        }

        if(mp_rat_is_integer(a->op.num) && mp_rat_compare_zero(a->op.num) > 0) {
            mp_rat accumulator;
            mp_int i;

            if(flags & EVAL_FACTORIAL_FULL
            || (flags & EVAL_FACTORIAL_SMALL && factorial_in_small_range(a))) {
                accumulator = num_FromInt(1);
                i = mp_int_alloc();
                mp_int_init_copy(i, &a->op.num->num);

                while(mp_int_compare_zero(i) != 0) {
                    mp_rat_mul_int(accumulator, i, accumulator);
                    mp_int_sub_value(i, 1, i);
                }

                replace_node(e, ast_MakeNumber(accumulator));

                mp_int_free(i);

                return true;
            }

        }

    }

    return false;
}

/*Simplifies expressions like 5 + 5 to 10*/
bool eval(pcas_ast_t *e, unsigned short flags) {

    bool changed = false;
    pcas_ast_t *current;

    /*Get a head start to evaluate the identity ln(A^B)=Bln(A)
    before child power node is evaluated*/
    if(isoptype(e, OP_LOG))
        changed |= eval_log(e, flags);

    if(e->type != NODE_OPERATOR)
        return false;

    for(current = e->op.operator.base; current != NULL; current = current->next) {
        changed |= eval(current, flags);
    }

    if(is_op_commutative(optype(e))) {
        changed |= eval_commutative(e, flags);
    } else {

        /*Simplify pow, root, log, factorial*/
        switch(optype(e)) {
            case OP_DIV: changed |= eval_div(e, flags); break;
            case OP_POW: changed |= eval_pow(e, flags); break;
            case OP_INT: changed |= eval_int(e, flags); break;
            case OP_ABS: changed |= eval_abs(e, flags); break;
            case OP_FACTORIAL: changed |= eval_factorial(e, flags); break;
            default:
                break;
        }
    }

    return changed;
}

bool substitute(pcas_ast_t *e, pcas_ast_t *from, pcas_ast_t *to) {

    if(ast_Compare(e, from)) {
        replace_node(e, ast_Copy(to));
        return true;
    }

    if(e->type == NODE_OPERATOR) {
        pcas_ast_t *child;
        bool changed = false;

        for(child = ast_ChildGet(e, 0); child != NULL; child = child->next)
            changed |= substitute(child, from, to);

        return changed;
    }

    return false;
}