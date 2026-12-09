/*
 * Educational Mini compiler.
 * Demonstrates the translation pipeline for documented Mini 1.0 programs.
 * Diagnostics and edge-case handling are intentionally limited.
 * See the project specification and documented limitations.
 */

#include "lexer.hpp"

#include "diagnostics.hpp"

#include <array>
#include <locale>
#include <sstream>
#include <string_view>
#include <utility>

namespace mini {
namespace {

bool isAsciiDigit(const char character) noexcept {
  return character >= '0' && character <= '9';
}

bool isAsciiAlpha(const char character) noexcept {
  return (character >= 'a' && character <= 'z') ||
         (character >= 'A' && character <= 'Z') || character == '_';
}

bool isAsciiAlphaNumeric(const char character) noexcept {
  return isAsciiAlpha(character) || isAsciiDigit(character);
}

struct Keyword {
  std::string_view text;
  TokenKind kind;
};

constexpr std::array<Keyword, 12> keywords{{
    {"fun", TokenKind::Fun},       {"var", TokenKind::Var},
    {"return", TokenKind::Return}, {"if", TokenKind::If},
    {"else", TokenKind::Else},     {"for", TokenKind::For},
    {"print", TokenKind::Print},   {"true", TokenKind::True},
    {"false", TokenKind::False},   {"nil", TokenKind::Nil},
    {"and", TokenKind::And},       {"or", TokenKind::Or},
}};

// DATE: calendar rules used to check a date literal while lexing.
bool isLeapYear(const int year) noexcept {
  // every 4th year is a leap year, except centuries, except every 400th year
  return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int daysInMonth(const int year, const int month) noexcept {
  constexpr std::array<int, 12> days{{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}};
  if (month == 2 && isLeapYear(year)){
    return 29; // february has an extra day in a leap year
  }
  return days[month - 1];
}
// done

TokenKind identifierKind(const std::string_view text) noexcept {
  for (const auto &keyword : keywords) {
    if (text == keyword.text) {
      return keyword.kind;
    }
  }
  return TokenKind::Identifier;
}

class Lexer {
public:
  explicit Lexer(const SourceText &source)
      : source_(source), contents_(source.contents()) {}

  std::vector<Token> run() {
    while (!atEnd()) {
      start_ = current_;
      scanToken();
    }

    tokens_.push_back(Token{TokenKind::EndOfFile, source_.span(current_), "",
                            std::monostate{}});
    return std::move(tokens_);
  }

private:
  bool atEnd() const noexcept { return current_ >= contents_.size(); }

  char advance() noexcept { return contents_[current_++]; }

  char peek() const noexcept { return atEnd() ? '\0' : contents_[current_]; }

  char peekNext() const noexcept {
    return current_ + 1 >= contents_.size() ? '\0'
                                            : contents_[current_ + 1];
  }

  bool match(const char expected) noexcept {
    if (atEnd() || contents_[current_] != expected) {
      return false;
    }
    ++current_;
    return true;
  }

  void addToken(const TokenKind kind,
                TokenLiteral literal = std::monostate{}) {
    const auto length = current_ - start_;
    tokens_.push_back(Token{kind, source_.span(start_, length),
                            std::string(contents_.substr(start_, length)),
                            std::move(literal)});
  }

  [[noreturn]] void unexpectedCharacter(const char character) const {
    std::string printable(1, character);
    throw CompileError(Phase::Lex, source_.name(), source_.span(start_, 1),
                       "unexpected character '" + printable + "'");
  }

  void scanToken() {
    const char character = advance();
    switch (character) {
    case '(':
      addToken(TokenKind::LeftParen);
      return;
    case ')':
      addToken(TokenKind::RightParen);
      return;
    case '{':
      addToken(TokenKind::LeftBrace);
      return;
    case '}':
      addToken(TokenKind::RightBrace);
      return;
    case ',':
      addToken(TokenKind::Comma);
      return;
    case ';':
      addToken(TokenKind::Semicolon);
      return;
    case '+':
      addToken(TokenKind::Plus);
      return;
    case '-':
      addToken(TokenKind::Minus);
      return;
    case '*':
      addToken(TokenKind::Star);
      return;
    case '!':
      addToken(match('=') ? TokenKind::BangEqual : TokenKind::Bang);
      return;
    case '=':
      addToken(match('=') ? TokenKind::EqualEqual : TokenKind::Equal);
      return;
    case '<':
      addToken(match('=') ? TokenKind::LessEqual : TokenKind::Less);
      return;
    case '>':
      addToken(match('=') ? TokenKind::GreaterEqual : TokenKind::Greater);
      return;
    case '/':
      if (match('/')) {
        while (!atEnd() && peek() != '\n' && peek() != '\r') {
          advance();
        }
        return;
      }
      addToken(TokenKind::Slash);
      return;
    case '"':
      string();
      return;
    case '@':
      date(); // DATE: date literal like @2024-02-29
      return;
    case ' ':
    case '\t':
    case '\r':
    case '\n':
      return;
    default:
      if (isAsciiDigit(character)) {
        number();
        return;
      }
      if (isAsciiAlpha(character)) {
        identifier();
        return;
      }
      unexpectedCharacter(character);
    }
  }

  void identifier() {
    while (isAsciiAlphaNumeric(peek())) {
      advance();
    }

    const auto text = contents_.substr(start_, current_ - start_);
    addToken(identifierKind(text));
  }

  void number() {
    while (isAsciiDigit(peek())) {
      advance();
    }

    if (peek() == '.' && isAsciiDigit(peekNext())) {
      advance();
      while (isAsciiDigit(peek())) {
        advance();
      }
    }

    const std::string text(contents_.substr(start_, current_ - start_));
    std::istringstream input(text);
    input.imbue(std::locale::classic());
    double value = 0.0;
    input >> value;
    if (!input) {
      throw CompileError(Phase::Lex, source_.name(),
                         source_.span(start_, current_ - start_),
                         "invalid number literal");
    }
    addToken(TokenKind::Number, value);
  }

  // DATE: read @YYYY-MM-DD, check that the date exists, then add its token.
  int readDigits(const int count) {
    int value = 0;
    for (int i = 0; i < count; ++i){
      if (!isAsciiDigit(peek())){
        badDateShape(); // too few digits in this part
      }
      value = value * 10 + (advance() - '0');
    }
    return value;
  }

  [[noreturn]] void badDateShape() const {
    throw CompileError(Phase::Lex, source_.name(),
                       source_.span(start_, current_ - start_),
                       "date literal must look like @YYYY-MM-DD");
  }

  void date() {
    // '@' was already consumed by scanToken, so start with the year
    const int year = readDigits(4);
    if (!match('-')){
      badDateShape();
    }
    const int month = readDigits(2);
    if (!match('-')){
      badDateShape();
    }
    const int day = readDigits(2);

    if (isAsciiAlphaNumeric(peek())){
      badDateShape(); // something like @2024-01-011 is not a date
    }

    // the shape is right, now check the calendar
    const bool exists = year >= 1 && month >= 1 && month <= 12 &&
                        day >= 1 && day <= daysInMonth(year, month);
    if (!exists){
      // text without the '@', e.g. 2023-02-29
      const std::string text(contents_.substr(start_ + 1, current_ - start_ - 1));
      throw CompileError(Phase::Lex, source_.name(),
                         source_.span(start_, current_ - start_),
                         "invalid date '" + text + "'");
    }

    addToken(TokenKind::Date, DateLiteral{year, month, day});
  }
  // done

  void string() {
    while (!atEnd() && peek() != '"' && peek() != '\r' && peek() != '\n') {
      if (peek() == '\\') {
        throw CompileError(Phase::Lex, source_.name(),
                           source_.span(current_, 1),
                           "backslash is not allowed in a string literal");
      }
      advance();
    }

    if (!match('"')) {
      throw CompileError(Phase::Lex, source_.name(),
                         source_.span(start_, current_ - start_),
                         "unterminated string literal");
    }

    const auto contents_start = start_ + 1;
    const auto contents_length = current_ - start_ - 2;
    addToken(TokenKind::String,
             std::string(contents_.substr(contents_start, contents_length)));
  }

  const SourceText &source_;
  std::string_view contents_;
  std::vector<Token> tokens_;
  std::size_t start_{0};
  std::size_t current_{0};
};

} // namespace

std::vector<Token> scan(const SourceText &source) { return Lexer(source).run(); }

} // namespace mini
