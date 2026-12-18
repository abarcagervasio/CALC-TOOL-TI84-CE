<div align="center">
  <h1>CALC-TOOL-TI84-CE</h1>
  <p><em>A fast, native-C symbolic calculus &amp; algebra engine for the TI-84 Plus CE&mdash;solving integrals, derivatives, polynomial long division, and MVT right on your calculator.</em></p>
  <p>by <strong>Gervasio Abarca</strong> &bull; v1.1</p>

  <p>
    <a href="https://github.com/abarcagervasio/CALC-TOOL-TI84-CE/releases/latest">
      <img src="https://img.shields.io/github/v/release/abarcagervasio/CALC-TOOL-TI84-CE?label=Latest%20Release&color=brightgreen" alt="Latest Release">
    </a>
    <img src="https://img.shields.io/badge/Platform-TI--84%20Plus%20CE-blue" alt="TI-84 Plus CE">
    <a href="LICENSE">
      <img src="https://img.shields.io/badge/License-MIT-lightgrey" alt="MIT License">
    </a>
    <a href="https://buymeacoffee.com/gervasio" target="_blank">
      <img src="https://img.shields.io/badge/Buy%20Me%20a%20Coffee-FFDD00?logo=buy-me-a-coffee&logoColor=black" alt="Buy Me a Coffee">
    </a>
  </p>

  <p>
    <a href="#features">Features</a> &bull;
    <a href="#screenshots">Screenshots</a> &bull;
    <a href="#installation">Quick Install</a> &bull;
    <a href="#built-in-formulas">Formulas</a> &bull;
    <a href="#support">Support</a>
  </p>

  <p>
    <a href="https://github.com/abarcagervasio/CALC-TOOL-TI84-CE/releases/latest">
      <img src="https://img.shields.io/badge/Download-CALCTOOL.8xp-6f42c1?style=for-the-badge&logo=github&logoColor=white" alt="Download CALCTOOL.8xp">
    </a>
  </p>

  <img src="screenshots/gui_main.jpeg" alt="CALC-TOOL-TI84-CE Main Interface" width="420">
</div>

---

## Features

| Operation | What It Solves |
| :--- | :--- |
| **Integral** | Power rule, `1/x^n`, fractional roots, `u`-substitution, integration by parts, automatic polynomial long division, and `+ C` |
| **Derivative** | 1st & higher-order derivatives via product, quotient, power, and chain rules |
| **Poly Div** | Exact Euclidean division `P(x)/D(x) -> Q(x) + R(x)/D(x)` for linear & higher-degree divisors |
| **MVT Int** | Computes `f_avg` over `[a, b]` and solves `f(c) = f_avg` for `c` in `[a, b]` |
| **Simplify** | Rational cancellation, log/exp rules, trig, hyperbolic, and complex identities |
| **Expand** | Memory-safe polynomial expansion & like-term combining |
| **Evaluate** | Exact arbitrary-precision rational, radical, and trig evaluation with substitution |
| **Formulas** | Built-in 5-page Calculus I & II reference sheet (Theorems 6.1.3 & 5.1.2) |

---

## Screenshots

<table>
  <tr>
    <td align="center" width="50%">
      <img src="screenshots/integration_1.jpeg" alt="Integration - Denominator Power & Long Division" width="360"><br>
      <strong>Integral (Power &amp; Long Division)</strong><br>
      <code>1/X^2 + (X^3+3X)/(X^2+1)</code> &rarr; <code>-1/X + X^2/2 + ln(|X^2+1|) + C</code>
    </td>
    <td align="center" width="50%">
      <img src="screenshots/integration_2.png" alt="Integration - Exp, Cyclic IBP, and x^2 ln(x)" width="360"><br>
      <strong>Integral (u-Sub &amp; IBP)</strong><br>
      <code>3^(2X) + e^(2X)sin(3X) + X^2ln(X)</code> &rarr; exact antiderivative <code>+ C</code>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="screenshots/differentiation.jpeg" alt="Differentiation" width="360"><br>
      <strong>Derivative</strong><br>
      <code>e^(-X^2)*sin(3X) + ln(X^2+1)</code> &rarr; <code>2X/(X^2+1) + (3cos(3X)-2Xsin(3X))/e^(X^2)</code>
    </td>
    <td align="center" width="50%">
      <img src="screenshots/poly_div.jpeg" alt="Polynomial Long Division" width="360"><br>
      <strong>Poly Div</strong><br>
      <code>(-5X^3-12X^2+2X+13)/(X+2)</code> &rarr; <code>-5X^2 - 2X + 6 + 1/(X+2)</code>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="screenshots/mvt_int.jpeg" alt="Mean Value Theorem for Integrals" width="360"><br>
      <strong>MVT Int</strong><br>
      <code>sqrt(X)</code> on <code>[0, 16]</code> &rarr; <code>f_avg = 2.66667</code>, <code>c = 7.111111</code>
    </td>
    <td align="center" width="50%">
      <img src="screenshots/simplification.jpeg" alt="Simplification" width="360"><br>
      <strong>Simplify</strong><br>
      <code>(X^2-9)/(X-3) + ln(e^(2X)) + sin(X)^2 + cos(X)^2</code> &rarr; <code>3X + 4</code>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="screenshots/expansion.jpeg" alt="Expansion" width="360"><br>
      <strong>Expand</strong><br>
      <code>(2X-1)^3 - (X+1)^2(X-2)</code> &rarr; <code>7X^3 - 12X^2 + 9X + 1</code>
    </td>
    <td align="center" width="50%">
      <img src="screenshots/evaluate.jpeg" alt="Exact Evaluation" width="360"><br>
      <strong>Evaluate</strong><br>
      <code>(X^(3/2)+ln(e^(2X)))/(X-1) + cos(pi*X) - sqrt(9X)</code> at <code>X = 4</code> &rarr; <code>1/3</code>
    </td>
  </tr>
  <tr>
    <td align="center" colspan="2">
      <img src="screenshots/formulas_viewer.jpeg" alt="Built-in Formulas Reference Viewer" width="360"><br>
      <strong>Formulas Viewer (5 Pages)</strong><br>
      On-calculator reference for Theorem 6.1.3 &amp; Theorem 5.1.2 (<code>&lt; Prev | Next &gt; | [CLEAR] Back</code>)
    </td>
  </tr>
</table>

---

## Installation

> [!IMPORTANT]
> **TI-84 Plus CE OS 5.5+ Requirement:** Calculators running **OS 5.5 or newer** require the **[arTIfiCE](https://yvantt.github.io/arTIfiCE/)** shell (or Cesium) to run C/ASM programs like `CALCTOOL.8xp`.

1. **Download:** Grab **`CALCTOOL.8xp`** from [Releases](https://github.com/abarcagervasio/CALC-TOOL-TI84-CE/releases/latest) and the [TI-84 Plus CE C Libraries](https://github.com/CE-Programming/libraries/releases) (`clibs.8xg`).
2. **Transfer & Archive:** Send both files to your calculator using **TI Connect CE** and store **`CALCTOOL.8xp` in Archive** (keeps RAM free for CAS operations).
3. **Run `CALCTOOL`:**
   - **OS 5.5+:** Open **arTIfiCE** (`APPS` &rarr; `CabriJr` &rarr; `ARTFICE`) and launch **`CALCTOOL`**.
   - **OS 5.4 & earlier:** Run `Asm(prgmCALCTOOL)` (or `prgmCALCTOOL`) from the `PRGM` menu.

> **Quick Use:** Enter an expression in **`Y1`**, launch **`CALCTOOL`**, pick an operation, and view the symbolic answer in **`Y2`**.

---

## Built-in Formulas

<details>
<summary>📖 View All Built-in Formulas (5 Pages)</summary>

<br>

**Page 1/5 — Theorem 6.1.3: Inverse Trig Integrals ($a > 0$)**
1. `int 1/(a^2 + x^2) dx = (1/a)*tan^-1(x/a) + C`
2. `int 1/sqrt(a^2 - x^2) dx = sin^-1(x/a) + C`
3. `int 1/(x*sqrt(x^2 - a^2)) dx = (1/a)*sec^-1(|x|/a) + C`

**Pages 2–3/5 — Theorem 5.1.2: Derivative Rules (1–14)**
1. `d/dx [c*f(x)] = c * f'(x)`
2. `d/dx [f(x) +/- g(x)] = f'(x) +/- g'(x)`
3. `d/dx [C] = 0`
4. `d/dx [x] = 1`
5. `d/dx [x^n] = n * x^(n-1)`
6. `d/dx [sin(x)] = cos(x)`
7. `d/dx [cos(x)] = -sin(x)`
8. `d/dx [tan(x)] = sec^2(x)`
9. `d/dx [csc(x)] = -csc(x)*cot(x)`
10. `d/dx [sec(x)] = sec(x)*tan(x)`
11. `d/dx [cot(x)] = -csc^2(x)`
12. `d/dx [e^x] = e^x`
13. `d/dx [a^x] = ln(a) * a^x`
14. `d/dx [ln(x)] = 1/x`

**Pages 4–5/5 — Theorem 5.1.2: Integral Rules (1–14)**
1. `int c*f(x) dx = c * int f(x) dx`
2. `int (f(x) +/- g(x)) dx = int f(x)dx +/- int g(x)dx`
3. `int 0 dx = C`
4. `int 1 dx = int dx = x + C`
5. `int x^n dx = (1/(n+1))*x^(n+1) + C  (n != -1)`
6. `int cos(x) dx = sin(x) + C`
7. `int sin(x) dx = -cos(x) + C`
8. `int sec^2(x) dx = tan(x) + C`
9. `int csc(x)*cot(x) dx = -csc(x) + C`
10. `int sec(x)*tan(x) dx = sec(x) + C`
11. `int csc^2(x) dx = -cot(x) + C`
12. `int e^x dx = e^x + C`
13. `int a^x dx = (1/ln(a)) * a^x + C`
14. `int (1/x) dx = ln|x| + C`

</details>

<details>
<summary>⚙️ TI-Basic Scripting Commands</summary>

<br>

Store a command string in `Ans`, then run `CALCTOOL` (`Ans` is set to `1` on success, `0` on failure):

| Command | Example in `Ans` | Description |
| :--- | :--- | :--- |
| **`INT`** | `"INT,Y1,Y2,X"` | Symbolic antiderivative of `Y1` w.r.t. `X` &rarr; `Y2` |
| **`DERIV`** | `"DERIV,Y1,Y2,X"` | Symbolic derivative of `Y1` w.r.t. `X` &rarr; `Y2` |
| **`PDIV`** | `"PDIV,Y1,Y2,X"` | Polynomial long division of `Y1` w.r.t. `X` &rarr; `Y2` |
| **`MVT`** | `"MVT,Y1,Y2,X,0,16"` | MVT for integrals on `[0, 16]` (`c` &rarr; `Y2`) |
| **`SIMP`** | `"SIMP,Y1,Y2"` | Simplify `Y1` using all identities &rarr; `Y2` |
| **`EXP`** | `"EXP,Y1,Y2"` | Expand products &amp; powers in `Y1` &rarr; `Y2` |
| **`EVAL`** | `"EVAL,Y1,Y2"` | Exact arbitrary-precision evaluation of `Y1` &rarr; `Y2` |
| **`SUB`** | `"SUB,Y1,Y2,Str1,Str2"` | Substitute `Str1` with `Str2` in `Y1` &rarr; `Y2` |

</details>

<details>
<summary>🛠️ Building from Source (CEdev)</summary>

<br>

Requires the [CE C Toolchain (CEdev)](https://github.com/CE-Programming/toolchain):

```bash
git clone https://github.com/abarcagervasio/CALC-TOOL-TI84-CE.git
cd CALC-TOOL-TI84-CE
make
```

The compiled program is generated at **`bin/CALCTOOL.8xp`**.

</details>

---

## Support

If **CALC-TOOL-TI84-CE** helped you in calculus or saved you time on your TI-84 Plus CE, consider supporting ongoing development and future open-source STEM tools:

<p>
  <a href="https://buymeacoffee.com/gervasio" target="_blank">
    <img src="https://img.shields.io/badge/Buy%20Me%20a%20Coffee-Support%20My%20Work-FFDD00?style=for-the-badge&logo=buy-me-a-coffee&logoColor=black" alt="Buy Me a Coffee">
  </a>
</p>

Direct link: [https://buymeacoffee.com/gervasio](https://buymeacoffee.com/gervasio)

---

## License

Released under the MIT License — see [`LICENSE`](LICENSE) for details.
