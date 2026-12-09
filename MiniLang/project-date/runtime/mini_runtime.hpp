/*
 * Educational Mini compiler runtime.
 * Supports documented Mini 1.0 programs on the intentional happy path.
 * Diagnostics and edge-case handling are intentionally limited.
 * See the project specification and documented limitations.
 */

#pragma once

#include <cmath>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>

namespace mini {

// DATE: a date is stored as a day number: days since 1970-01-01.
// That makes date + days and date - date plain integer arithmetic.
struct Date {
  long long days;
};

inline bool operator==(const Date &left, const Date &right) {
  return left.days == right.days;
}
inline bool operator!=(const Date &left, const Date &right) {
  return !(left == right);
}
// done

using Value = std::variant<std::monostate, double, bool, std::string, Date>;

class RuntimeError final : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

// DATE: convert between year-month-day and a day number.
// Uses Howard Hinnant's civil calendar algorithm: shift the year so it starts
// in March, so the leap day (Feb 29) is the last day of the shifted year.
inline long long daysFromCivil(long long year, const int month, const int day) {
  year -= month <= 2 ? 1 : 0;                      // jan and feb count as the previous year
  const long long era = (year >= 0 ? year : year - 399) / 400; // 400-year cycles
  const long long year_of_era = year - era * 400;              // 0..399
  const long long day_of_year =
      (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1; // 0..365, march = 0
  const long long day_of_era =
      year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
  return era * 146097 + day_of_era - 719468; // 719468 days from 0000-03-01 to 1970-01-01
}

inline void civilFromDays(long long days, long long &year, int &month, int &day) {
  days += 719468;
  const long long era = (days >= 0 ? days : days - 146096) / 146097;
  const long long day_of_era = days - era * 146097;                       // 0..146096
  const long long year_of_era =
      (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
  const long long day_of_year =
      day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
  const long long shifted_month = (5 * day_of_year + 2) / 153;           // 0..11, march = 0
  day = static_cast<int>(day_of_year - (153 * shifted_month + 2) / 5 + 1);
  month = static_cast<int>(shifted_month < 10 ? shifted_month + 3 : shifted_month - 9);
  year = year_of_era + era * 400 + (month <= 2 ? 1 : 0); // undo the march shift
}

// DATE: a date result must stay in the same range a literal may have,
// 0001-01-01 to 9999-12-31, so every date can be written as @YYYY-MM-DD.
inline Date checkedDate(const long long days) {
  if (days < daysFromCivil(1, 1, 1) || days > daysFromCivil(9999, 12, 31)) {
    throw RuntimeError("date out of range (0001-01-01 to 9999-12-31)");
  }
  return Date{days};
}
// done

inline Date makeDate(const int year, const int month, const int day) {
  return Date{daysFromCivil(year, month, day)};
}

// a number of days added to a date must be a whole number
inline long long requireWholeDays(const double number, const char *context) {
  if (number != std::floor(number) || !std::isfinite(number)) {
    throw RuntimeError(std::string(context) + " must be a whole number of days");
  }
  if (std::fabs(number) > 1e9) { // always out of range, and too big to convert safely
    throw RuntimeError("date out of range (0001-01-01 to 9999-12-31)");
  }
  return static_cast<long long>(number);
}
// done

inline double requireNumber(const Value &value, const char *context) {
  if (const auto *number = std::get_if<double>(&value)) {
    return *number;
  }
  throw RuntimeError(std::string(context) + " must be number");
}

inline bool requireBool(const Value &value, const char *context) {
  if (const auto *boolean = std::get_if<bool>(&value)) {
    return *boolean;
  }
  throw RuntimeError(std::string(context) + " must be bool");
}

inline Value addValues(const Value &left, const Value &right) {
  const auto *left_number = std::get_if<double>(&left);
  const auto *right_number = std::get_if<double>(&right);
  if (left_number != nullptr && right_number != nullptr) {
    return Value{*left_number + *right_number};
  }

  // DATE: date + days or days + date gives a new date
  const auto *left_date = std::get_if<Date>(&left);
  const auto *right_date = std::get_if<Date>(&right);
  if (left_date != nullptr && right_date != nullptr) {
    throw RuntimeError("operator '+' cannot add two dates");
  }
  if (left_date != nullptr && right_number != nullptr) {
    return Value{checkedDate(left_date->days + requireWholeDays(*right_number, "right operand of '+'"))};
  }
  if (left_number != nullptr && right_date != nullptr) {
    return Value{checkedDate(right_date->days + requireWholeDays(*left_number, "left operand of '+'"))};
  }
  // done

  throw RuntimeError("operator '+' expects two numbers");
}

inline Value subtractValues(const Value &left, const Value &right) {
  // DATE: date - date gives the days between them, date - days gives a date
  if (const auto *left_date = std::get_if<Date>(&left)) {
    if (const auto *right_date = std::get_if<Date>(&right)) {
      return Value{static_cast<double>(left_date->days - right_date->days)};
    }
    const double days = requireNumber(right, "right operand of '-'");
    return Value{checkedDate(left_date->days - requireWholeDays(days, "right operand of '-'"))};
  }
  // done
  const double left_number = requireNumber(left, "left operand of '-'");
  const double right_number = requireNumber(right, "right operand of '-'");
  return Value{left_number - right_number};
}

inline Value multiplyValues(const Value &left, const Value &right) {
  const double left_number = requireNumber(left, "left operand of '*'");
  const double right_number = requireNumber(right, "right operand of '*'");
  return Value{left_number * right_number};
}

inline Value negateValue(const Value &value) {
  return Value{-requireNumber(value, "operand of unary '-'")};
}

inline Value logicalNotValue(const Value &value) {
  return Value{!requireBool(value, "operand of '!'")};
}

inline Value lessValues(const Value &left, const Value &right) {
  // DATE: two dates compare by day number, the earlier date is smaller
  const auto *left_date = std::get_if<Date>(&left);
  const auto *right_date = std::get_if<Date>(&right);
  if (left_date != nullptr && right_date != nullptr) {
    return Value{left_date->days < right_date->days};
  }
  const double left_number = requireNumber(left, "left operand of '<'");
  const double right_number = requireNumber(right, "right operand of '<'");
  return Value{left_number < right_number};
}

inline Value lessEqualValues(const Value &left, const Value &right) {
  // DATE: two dates compare by day number, the earlier date is smaller
  const auto *left_date = std::get_if<Date>(&left);
  const auto *right_date = std::get_if<Date>(&right);
  if (left_date != nullptr && right_date != nullptr) {
    return Value{left_date->days <= right_date->days};
  }
  const double left_number = requireNumber(left, "left operand of '<='");
  const double right_number = requireNumber(right, "right operand of '<='");
  return Value{left_number <= right_number};
}

inline Value greaterValues(const Value &left, const Value &right) {
  // DATE: two dates compare by day number, the earlier date is smaller
  const auto *left_date = std::get_if<Date>(&left);
  const auto *right_date = std::get_if<Date>(&right);
  if (left_date != nullptr && right_date != nullptr) {
    return Value{left_date->days > right_date->days};
  }
  const double left_number = requireNumber(left, "left operand of '>'");
  const double right_number = requireNumber(right, "right operand of '>'");
  return Value{left_number > right_number};
}

inline Value greaterEqualValues(const Value &left, const Value &right) {
  // DATE: two dates compare by day number, the earlier date is smaller
  const auto *left_date = std::get_if<Date>(&left);
  const auto *right_date = std::get_if<Date>(&right);
  if (left_date != nullptr && right_date != nullptr) {
    return Value{left_date->days >= right_date->days};
  }
  const double left_number = requireNumber(left, "left operand of '>='");
  const double right_number = requireNumber(right, "right operand of '>='");
  return Value{left_number >= right_number};
}

inline Value equalValues(const Value &left, const Value &right) {
  return Value{left == right};
}

inline Value notEqualValues(const Value &left, const Value &right) {
  return Value{left != right};
}

inline std::string formatValueForOutput(const Value &value) {
  if (const auto *number = std::get_if<double>(&value)) {
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << *number;
    return output.str();
  }
  if (const auto *boolean = std::get_if<bool>(&value)) {
    return *boolean ? "true" : "false";
  }
  if (const auto *string = std::get_if<std::string>(&value)) {
    return *string;
  }
  // DATE: print a date as YYYY-MM-DD
  if (const auto *date = std::get_if<Date>(&value)) {
    long long year = 0;
    int month = 0;
    int day = 0;
    civilFromDays(date->days, year, month, day);
    std::ostringstream output;
    output << std::setfill('0') << std::setw(4) << year << '-' << std::setw(2)
           << month << '-' << std::setw(2) << day;
    return output.str();
  }
  // done
  return "nil";
}

inline void printValue(const Value &value) {
  std::cout << formatValueForOutput(value) << '\n';
}

} // namespace mini
