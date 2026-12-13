#pragma once
#include <cmath>
#include <cstdio>
#include <string>

namespace astro {

constexpr double kJ2000 = 2451545.0;          // JD of 2000-01-01 12:00 TT
constexpr double kDaysPerCentury = 36525.0;

struct CalendarDate {
    int year = 2000, month = 1, day = 1;
    int hour = 12, minute = 0;
    double second = 0.0;
};

// Gregorian calendar -> Julian Date (Meeus, ch. 7). Valid for all dates after 1582.
inline double julianDate(const CalendarDate& c) {
    int y = c.year, m = c.month;
    if (m <= 2) { y -= 1; m += 12; }
    int A = y / 100;
    int B = 2 - A + A / 4;
    double dayFrac = c.day + (c.hour + (c.minute + c.second / 60.0) / 60.0) / 24.0;
    return std::floor(365.25 * (y + 4716)) + std::floor(30.6001 * (m + 1)) + dayFrac + B - 1524.5;
}

inline CalendarDate calendarDate(double jd) {
    jd += 0.5;
    double Z = std::floor(jd);
    double F = jd - Z;
    double A = Z;
    if (Z >= 2299161) {
        double alpha = std::floor((Z - 1867216.25) / 36524.25);
        A = Z + 1 + alpha - std::floor(alpha / 4);
    }
    double B = A + 1524;
    double C = std::floor((B - 122.1) / 365.25);
    double D = std::floor(365.25 * C);
    double E = std::floor((B - D) / 30.6001);
    double dayf = B - D - std::floor(30.6001 * E) + F;
    CalendarDate c;
    c.day = int(dayf);
    double h = (dayf - c.day) * 24.0;
    c.hour = int(h);
    double mi = (h - c.hour) * 60.0;
    c.minute = int(mi);
    c.second = (mi - c.minute) * 60.0;
    c.month = int(E < 14 ? E - 1 : E - 13);
    c.year = int(c.month > 2 ? C - 4716 : C - 4715);
    return c;
}

inline std::string formatDate(double jd) {
    CalendarDate c = calendarDate(jd);
    char buf[64];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d:%02d", c.year, c.month, c.day, c.hour, c.minute);
    return buf;
}

inline double centuriesSinceJ2000(double jd) { return (jd - kJ2000) / kDaysPerCentury; }

} // namespace astro
