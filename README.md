<div align="center">
  <h1>CALC-TOOL-TI84-CE</h1>
  <p><strong>Symbolic Calculus &amp; Computer Algebra System for the TI-84 Plus CE</strong></p>
  <p><em>by Gervasio Abarca &mdash; v1.1</em></p>
  <p>
    <img src="https://img.shields.io/badge/Platform-TI--84%20Plus%20CE%20(eZ80)-blue" alt="Platform">
    <img src="https://img.shields.io/badge/Language-C%20(CEdev)-brightgreen" alt="Language">
    <img src="https://img.shields.io/badge/Version-1.1-informational" alt="Version">
    <img src="https://img.shields.io/badge/License-MIT-lightgrey" alt="License">
  </p>
  <p>
    <a href="https://buymeacoffee.com/gervasio" target="_blank">
      <img src="https://img.shields.io/badge/Buy%20Me%20a%20Coffee-Support%20My%20Work-FFDD00?style=for-the-badge&logo=buy-me-a-coffee&logoColor=black" alt="Buy Me a Coffee">
    </a>
  </p>
</div>

---

## Overview

**CALC-TOOL-TI84-CE** is a fast, memory-safe Computer Algebra System (CAS) written in C for the TI-84 Plus CE (48 MHz eZ80 processor). Engineered specifically for the calculator's ~24 KB user RAM constraints, it provides exact symbolic algebra, differential calculus, and a Calculus I & II symbolic integration engine through both an on-calculator GUI and a TI-Basic scripting interface.

---

## Key Features

- **Symbolic Integration (`Integral`):** Fast, crash-proof Calculus I & II antiderivative engine (`src/cas/integral.c`) supporting:
  - Linearity ($\int (f + g)\,dx$) and constant multiples ($\int c \cdot f(x)\,dx$)
  - Integer, negative, and fractional powers & roots ($x^n$, $1/x^n$, $\sqrt[n]{x^m}$)
  - General exponentials ($a^x$, $e^x$, $a^u$, $e^u$), logarithms ($\ln(x)$), trigonometric, and inverse-trig antiderivatives
  - **$u$-Substitution:** composite powers ($u' u^n$, $u'/u^n$), exponentials ($u' e^u$, $u' a^u$), trig ($u'\sin(u)$, $u'\cos(u)$), and logarithmic quotients ($u'/u$)
  - **Integration by Parts:** $x^n \ln(x)$, $x^n e^{ax}$, $x \sin(ax)$, $x \cos(ax)$, and cyclic $e^{ax}\sin(bx)$ / $e^{ax}\cos(bx)$
  - **Squared Trig Reduction & Improper Rational Integrals:** $\sin^2(ax)$, $\cos^2(ax)$, $\tan^2(ax)$, plus automatic polynomial long division for $\deg(P) \ge \deg(Q)$
  - Automatically appends the constant of integration `+ C`
- **Symbolic Differentiation (`Derivative`):** Computes exact first and higher-order derivatives with respect to any variable ($A$–$Z$, $\theta$) using the product, quotient, power, and chain rules (`src/cas/derivative.c`).
- **Algebraic Simplification (`Simplify`):** Linear-factor rational cancellation (e.g., $\frac{x^2-9}{x-3} \to x+3$), fraction reduction, like-term combining, log/exponential cancellation ($\ln(e^u) \to u$), and trigonometric, hyperbolic, and complex identities (`src/cas/simplify.c`, `src/cas/eval.c`).
- **Polynomial Expansion (`Expand`):** Distributes products and expands polynomial powers with intermediate like-term combining to stay fast and memory-safe within the TI-84's RAM limits (`src/cas/expand.c`).
- **Exact Evaluation (`Evaluate`):** Arbitrary-precision rational, integer, radical, and exact trigonometric evaluation without floating-point rounding errors, plus symbolic expression substitution (`src/cas/eval.c`).
- **Polynomial Long Division (`Poly Div`):** Exact rational Euclidean division $P(x)/Q(x) \to \text{Quotient}(x) + \text{Remainder}(x)/Q(x)$ for any single-variable polynomials with $\deg(P) \ge \deg(Q) \ge 1$ (`src/cas/eval.c`).
- **Mean Value Theorem for Integrals (`MVT Int`):** Computes the average value $f_{\text{avg}} = \frac{1}{b-a}\int_a^b f(x)\,dx$ (symbolically via `integral()` with a composite Simpson's rule fallback) and finds $c \in [a, b]$ satisfying $f(c) = f_{\text{avg}}$ (`src/cas/mvt.c`).
- **Built-in Formulas Reference Viewer (`Formulas`):** Full-screen 5-page on-calculator cheat sheet covering Theorem 6.1.3 (Inverse Trig Integrals) and Theorem 5.1.2 (all 14 Derivative Rules and all 14 Integral Rules) (`src/calc/gui.c`).
- **Dual Interface:** Clean light-theme on-calculator GUI supporting `Y1`–`Y0`, `Str1`–`Str0`, and `Ans` (`src/calc/gui.c`), plus scriptable TI-Basic commands (`"SIMP"`, `"EVAL"`, `"SUB"`, `"EXP"`, `"DERIV"`, `"INT"`, `"PDIV"`, `"MVT"`) via `src/calc/interface.c`.

---

## Screenshots

### 1. Main Interface (GUI)
Light-theme on-calculator interface (`CALC-TOOL-TI84-CE v1.1`) featuring all 8 tools — **Simplify**, **Evaluate**, **Expand**, **Derivative**, **Integral**, **Poly Div**, **MVT Int**, and **Formulas** — alongside `Input`/`Output` variable selectors (`Y1`–`Y0`, `Str1`–`Str0`, `Ans`).

<p align="center">
  <img src="screenshots/gui_main.jpeg" alt="Main Interface GUI" width="420">
</p>

### 2. Simplification
Rational cancellation, log/exponential cancellation, and trigonometric identity reduction:
`((X^2-9)/(X-3)) + ln(e^(2X)) + sin(X)^2 + cos(X)^2` &rarr; `3X + 4`

<p align="center">
  <img src="screenshots/simplification.jpeg" alt="Simplification Example" width="380">
</p>

### 3. Evaluate
Exact arbitrary-precision evaluation with substitution (no floating-point rounding errors):
`((X^(3/2) + ln(e^(2X)))/(X - 1)) + cos(pi*X) - sqrt(9X)` evaluated at `X = 4` &rarr; `1/3`

<p align="center">
  <img src="screenshots/evaluate.jpeg" alt="Evaluate Example" width="380">
</p>

### 4. Expansion
Polynomial power expansion and product distribution with like-term combining:
`(2X - 1)^3 - (X + 1)^2(X - 2)` &rarr; `7X^3 - 12X^2 + 9X + 1`

<p align="center">
  <img src="screenshots/expansion.jpeg" alt="Expansion Example" width="380">
</p>

### 5. Differentiation
Product, chain, exponential, trigonometric, and logarithmic differentiation:
`e^(-X^2)*sin(3X) + ln(X^2 + 1)` &rarr; `2X/(X^2+1) + (3cos(3X) - 2Xsin(3X))/e^(X^2)`

<p align="center">
  <img src="screenshots/differentiation.jpeg" alt="Differentiation Example" width="380">
</p>

### 6. Integration
**Denominator powers & automatic polynomial long division:**
`1/X^2 + (X^3 + 3X)/(X^2 + 1)` &rarr; `-1/X + X^2/2 + ln(|X^2 + 1|) + C`

<p align="center">
  <img src="screenshots/integration_1.jpeg" alt="Integration Example 1 - Denominator Power and Long Division" width="380">
</p>

**General exponential $u$-substitution, cyclic integration by parts, and polynomial-log IBP combined:**
`3^(2X) + e^(2X)sin(3X) + X^2ln(X)`

<p align="center">
  <img src="screenshots/integration_2.png" alt="Integration Example 2 - Exponential, Cyclic IBP, and x^2 ln(x)" width="380">
</p>

### 7. Polynomial Long Division (`Poly Div`)
Exact rational polynomial long division rewriting $P(x)/Q(x)$ as $\text{Quotient}(x) + \text{Remainder}(x)/Q(x)$:
`(-5X^3 - 12X^2 + 2X + 13)/(X + 2)` &rarr; `-5X^2 - 2X + 6 + 1/(X + 2)`

<p align="center">
  <img src="screenshots/poly_div.jpeg" alt="Polynomial Long Division Example" width="380">
</p>

### 8. Mean Value Theorem for Integrals (`MVT Int`)
Computes $f_{\text{avg}} = \frac{1}{b-a}\int_a^b f(x)\,dx$ and solves $f(c) = f_{\text{avg}}$ for $c \in [a, b]$:
`sqrt(X)` on `[0, 16]` &rarr; `f_avg = 2.66667`, `c = 7.111111` (written to `Y2`)

<p align="center">
  <img src="screenshots/mvt_int.jpeg" alt="Mean Value Theorem for Integrals Example" width="380">
</p>

### 9. Built-in Formulas Reference Viewer (`Formulas`)
Full-screen, 5-page light-theme reference sheet accessible directly from the left menu (navigate pages with `Left`/`Right` or `Up`/`Down`, press `CLEAR`, `2ND`, or `MODE` to return cleanly to the main menu):

<p align="center">
  <img src="screenshots/formulas_viewer.jpeg" alt="Built-in Formulas Reference Viewer Page 1/5" width="420">
</p>

#### Complete 5-Page Reference Content
- **Page 1/5 — Theorem 6.1.3: Inverse Trig Integrals ($a > 0$)** *(standard antiderivative forms yielding $\tan^{-1}$, $\sin^{-1}$, and $\sec^{-1}$)*:
  1. `int 1/(a^2 + x^2) dx = (1/a)*tan^-1(x/a) + C`
  2. `int 1/sqrt(a^2 - x^2) dx = sin^-1(x/a) + C`
  3. `int 1/(x*sqrt(x^2 - a^2)) dx = (1/a)*sec^-1(|x|/a) + C`
- **Pages 2–3/5 — Theorem 5.1.2: Derivative Rules (1–14)** *(core linearity, power, all 6 trig, exponential, and natural log differentiation rules)*:
  - **Page 2/5 (Rules 1–7):**
    1. `d/dx [c*f(x)] = c * f'(x)` *(Constant multiple)*
    2. `d/dx [f(x) +/- g(x)] = f'(x) +/- g'(x)` *(Sum / Difference)*
    3. `d/dx [C] = 0` *(Constant)*
    4. `d/dx [x] = 1` *(Identity)*
    5. `d/dx [x^n] = n * x^(n-1)` *(Power rule)*
    6. `d/dx [sin(x)] = cos(x)`
    7. `d/dx [cos(x)] = -sin(x)`
  - **Page 3/5 (Rules 8–14):**
    8. `d/dx [tan(x)] = sec^2(x)`
    9. `d/dx [csc(x)] = -csc(x)*cot(x)`
    10. `d/dx [sec(x)] = sec(x)*tan(x)`
    11. `d/dx [cot(x)] = -csc^2(x)`
    12. `d/dx [e^x] = e^x`
    13. `d/dx [a^x] = ln(a) * a^x`
    14. `d/dx [ln(x)] = 1/x`
- **Pages 4–5/5 — Theorem 5.1.2: Integral Rules (1–14)** *(core linearity, power, basic/squared/product trig, exponential, and reciprocal antiderivative rules)*:
  - **Page 4/5 (Rules 1–7):**
    1. `int c*f(x) dx = c * int f(x) dx` *(Constant multiple)*
    2. `int (f(x) +/- g(x)) dx = int f(x)dx +/- int g(x)dx` *(Sum / Difference)*
    3. `int 0 dx = C` *(Zero)*
    4. `int 1 dx = int dx = x + C` *(Constant `1`)*
    5. `int x^n dx = (1/(n+1))*x^(n+1) + C  (n != -1)` *(Power rule)*
    6. `int cos(x) dx = sin(x) + C`
    7. `int sin(x) dx = -cos(x) + C`
  - **Page 5/5 (Rules 8–14):**
    8. `int sec^2(x) dx = tan(x) + C`
    9. `int csc(x)*cot(x) dx = -csc(x) + C`
    10. `int sec(x)*tan(x) dx = sec(x) + C`
    11. `int csc^2(x) dx = -cot(x) + C`
    12. `int e^x dx = e^x + C`
    13. `int a^x dx = (1/ln(a)) * a^x + C`
    14. `int (1/x) dx = ln|x| + C`

---

## Installation

> [!IMPORTANT]
> **TI-84 Plus CE OS 5.5+ Requirement:** Calculators running **OS 5.5 or newer** have ASM execution disabled by default and **require the [arTIfiCE](https://yvantt.github.io/arTIfiCE/) jailbreak/shell program** (or a compatible launcher such as Cesium) to run ASM/C programs like `CALCTOOL.8xp`.

1. Download **`CALCTOOL.8xp`** from the [Releases](https://github.com/abarcagervasio/CALC-TOOL-TI84-CE/releases) page (or build it from source below).
2. Download the [TI-84 Plus CE C Libraries](https://github.com/CE-Programming/libraries/releases) (`clibs.8xg`).
3. Connect your calculator to your computer with **TI Connect CE**.
4. Send **`clibs.8xg`** and **`CALCTOOL.8xp`** to your calculator and store **`CALCTOOL.8xp` in Archive memory** (archiving prevents `ERR:MEMORY` and keeps RAM free for CAS operations).
5. Launch **`CALCTOOL`**:
   - **OS 5.5+:** Open **arTIfiCE** (via `APPS` &rarr; `CabriJr` &rarr; `ARTFICE`) and select **`CALCTOOL`**.
   - **OS 5.4 and earlier:** Run `Asm(prgmCALCTOOL)` (or `prgmCALCTOOL` on OS 5.3–5.4) from the `PRGM` menu.

---

## Usage Examples

### On-Calculator GUI (`Y1` &rarr; `Y2`)
1. Press **`Y=`** and enter your expression into **`Y1`** (for example, `(3X^2+1)(X^3+X)^4`).
2. Launch **`CALCTOOL`**.
3. Confirm **`Input`** is set to **`Y1`** and **`Output`** is set to **`Y2`** (or choose any `Y1`–`Y0`, `Str1`–`Str0`, or `Ans`).
4. Select an operation on the left (**Simplify**, **Evaluate**, **Expand**, **Derivative**, **Integral**, **Poly Div**, **MVT Int**, or **Formulas**), set options, bounds, or the variable of differentiation/integration (default `X`), and press **`ENTER`** on the action button.
5. Return to **`Y=`** to view the symbolic result in **`Y2`**.

### TI-Basic Scripting
Store a command string in `Ans`, then launch `CALCTOOL`:

| Operation | Command String in `Ans` | Description |
| :--- | :--- | :--- |
| **Integrate** | `"INT,Y1,Y2,X"` | Symbolic antiderivative of `Y1` w.r.t. `X` &rarr; `Y2` |
| **Differentiate** | `"DERIV,Y1,Y2,X"` | Symbolic derivative of `Y1` w.r.t. `X` &rarr; `Y2` |
| **Simplify** | `"SIMP,Y1,Y2"` | Simplify `Y1` using all identities &rarr; `Y2` |
| **Expand** | `"EXP,Y1,Y2"` | Expand products &amp; powers in `Y1` &rarr; `Y2` |
| **Evaluate** | `"EVAL,Y1,Y2"` | Exact arbitrary-precision evaluation of `Y1` &rarr; `Y2` |
| **Substitute** | `"SUB,Y1,Y2,Str1,Str2"` | Substitute `Str1` with `Str2` in `Y1` &rarr; `Y2` |
| **Poly Div** | `"PDIV,Y1,Y2,X"` | Polynomial long division of `Y1` w.r.t. `X` &rarr; `Y2` |
| **MVT Int** | `"MVT,Y1,Y2,X,0,16"` | Mean Value Theorem for Integrals on `[0, 16]` (`c` &rarr; `Y2`) |

After execution, `Ans` is set to `1` on success or `0` on failure.

---

## Building from Source

1. Install the [CE C Toolchain (CEdev)](https://github.com/CE-Programming/toolchain).
2. Clone the repository and build with `make`:
   ```bash
   git clone https://github.com/abarcagervasio/CALC-TOOL-TI84-CE.git
   cd CALC-TOOL-TI84-CE
   make
   ```
3. The compiled TI-84 Plus CE program is generated at **`bin/CALCTOOL.8xp`**.

---

## Roadmap

- [x] Algebraic simplification (rational cancellation, log/exp cancellation, trig/hyperbolic/complex identities)
- [x] Memory-safe polynomial expansion and exact arbitrary-precision evaluation
- [x] Symbolic differentiation (product, quotient, power, and chain rules)
- [x] Symbolic integration core (linearity, constant multiples, fractional powers/roots, general exponentials, elementary functions, `+ C`)
- [x] $u$-Substitution (composite powers, exponentials, trig, and $u'/u$)
- [x] Integration by parts ($x^n\ln(x)$, $x^n e^{ax}$, $x\sin/\cos(ax)$, cyclic $e^{ax}\sin/\cos(bx)$) and squared trig reduction
- [ ] Definite integrals ($\int_a^b f(x)\,dx$) via the Fundamental Theorem of Calculus
- [ ] Partial fraction decomposition for rational integrands
- [ ] Trigonometric substitution ($\sqrt{a^2 - x^2}$, $\sqrt{a^2 + x^2}$, $\sqrt{x^2 - a^2}$)
- [ ] Symbolic equation solving

---

## Support My Work

If **CALC-TOOL-TI84-CE** helped you in your calculus classes or saved you time on your TI-84 Plus CE, consider supporting ongoing development of this project and future open-source STEM tools:

<p>
  <a href="https://buymeacoffee.com/gervasio" target="_blank">
    <img src="https://img.shields.io/badge/Buy%20Me%20a%20Coffee-Support%20My%20Work-FFDD00?style=for-the-badge&logo=buy-me-a-coffee&logoColor=black" alt="Buy Me a Coffee">
  </a>
</p>

Direct link: [https://buymeacoffee.com/gervasio](https://buymeacoffee.com/gervasio)

---

## License

This project is licensed under the MIT License — see [`LICENSE`](LICENSE) for details.
