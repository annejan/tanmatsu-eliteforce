// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Included before each file of Raven's modules and of the bridge. Their code calls sqrt(), sin() and floor() with floats.
// In C++ that is the float function, but only if <math.h> is the one of the C++ library; here it is the one of C, and all
// of it went through doubles, which are software on this chip.
#pragma once
#ifdef __cplusplus
#include <cmath>
using std::acos;
using std::asin;
using std::atan;
using std::atan2;
using std::ceil;
using std::cos;
using std::exp;
using std::fabs;
using std::floor;
using std::fmod;
using std::log;
using std::pow;
using std::sin;
using std::sqrt;
using std::tan;
#endif
