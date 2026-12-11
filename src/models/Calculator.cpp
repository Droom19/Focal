#include "models/Calculator.h"

#include <cmath>

namespace {

constexpr double Pi = 3.14159265358979323846;
constexpr double E = 2.71828182845904523536;

struct Value {
    double number;
    bool percent = false;
};

double finite(double value)
{
    if (!std::isfinite(value))
        throw QStringLiteral("Result too large");
    return value;
}

bool digit(QChar ch)
{
    return ch >= u'0' && ch <= u'9';
}

class Parser {
public:
    Parser(const QString& expr, AngleMode mode, double ans)
        : expr(expr), mode(mode), ans(ans)
    {
    }

    double parse()
    {
        qsizetype parentheses = 0;
        for (const QChar ch : expr) {
            if (ch == u'(')
                ++parentheses;
            else if (ch == u')' && --parentheses < 0)
                throw QStringLiteral("Mismatched parentheses");
        }
        if (parentheses != 0)
            throw QStringLiteral("Mismatched parentheses");
        const double value = sum(0).number;
        peek();
        if (pos != expr.size())
            throw QStringLiteral("Syntax error");
        return value;
    }

private:
    QChar at(qsizetype index) const
    {
        return index < expr.size() ? expr.at(index) : QChar();
    }

    QChar peek()
    {
        while (at(pos).isSpace())
            ++pos;
        return at(pos);
    }

    bool take(QChar ch)
    {
        if (peek() != ch)
            return false;
        ++pos;
        return true;
    }

    void closeParen()
    {
        if (!take(u')'))
            throw QStringLiteral("Syntax error");
    }

    Value sum(int depth)
    {
        Value left = product(depth);
        while (true) {
            const bool add = take(u'+');
            if (!add && !take(u'-') && !take(u'\u2212'))
                return left;
            const Value right = product(depth);
            const double amount = right.percent ? left.number * right.number : right.number;
            left = {finite(add ? left.number + amount : left.number - amount)};
        }
    }

    Value product(int depth)
    {
        Value left = unary(depth);
        while (true) {
            const bool divide = take(u'/') || take(u'\u00f7');
            const QChar next = peek();
            if (!divide && !take(u'*') && !take(u'\u00d7')
                && next != u'(' && next != u'\u221a' && !next.isLetter()) {
                return left;
            }
            const double right = unary(depth).number;
            if (divide && right == 0)
                throw QStringLiteral("Division by zero");
            left = {finite(divide ? left.number / right : left.number * right)};
        }
    }

    Value unary(int depth)
    {
        if (depth >= 128)
            throw QStringLiteral("Syntax error");
        if (take(u'+'))
            return unary(depth + 1);
        if (take(u'-') || take(u'\u2212')) {
            Value value = unary(depth + 1);
            value.number = -value.number;
            return value;
        }
        if (take(u'\u221a'))
            return {squareRoot(unary(depth + 1).number)};
        Value base = postfix(depth);
        if (!take(u'^'))
            return base;
        const double exponent = unary(depth + 1).number;
        if (base.number < 0 && std::trunc(exponent) != exponent)
            throw QStringLiteral("Math error");
        return {finite(std::pow(base.number, exponent))};
    }

    Value postfix(int depth)
    {
        Value value = primary(depth);
        while (true) {
            if (take(u'!')) {
                const double n = value.number;
                if (n < 0 || n > 170 || std::trunc(n) != n)
                    throw QStringLiteral("Math error");
                double factorial = 1;
                for (int i = 2; i <= n; ++i)
                    factorial *= i;
                value = {factorial};
            } else if (take(u'%')) {
                value = {value.number / 100, true};
            } else {
                return value;
            }
        }
    }

    Value primary(int depth)
    {
        if (take(u'(')) {
            const Value value = sum(depth + 1);
            closeParen();
            return value;
        }
        if (take(u'\u03c0'))
            return {Pi};
        const QChar next = peek();
        if (digit(next) || next == u'.')
            return {literal()};
        if (!next.isLetter())
            throw QStringLiteral("Syntax error");

        const qsizetype start = pos;
        while (at(pos).isLetter() && at(pos) != u'\u03c0')
            ++pos;
        const QString name = expr.mid(start, pos - start).toLower();
        if (name == QStringLiteral("pi"))
            return {Pi};
        if (name == QStringLiteral("e"))
            return {E};
        if (name == QStringLiteral("ans"))
            return {finite(ans)};
        if (!take(u'('))
            throw QStringLiteral("Syntax error");
        const double first = sum(depth + 1).number;
        const bool hasSecond = take(u',');
        const double second = hasSecond ? sum(depth + 1).number : 0;
        closeParen();
        return {finite(function(name, first, hasSecond, second))};
    }

    double literal()
    {
        const qsizetype start = pos;
        while (digit(at(pos)))
            ++pos;
        if (at(pos) == u'.') {
            ++pos;
            while (digit(at(pos)))
                ++pos;
        }
        if (pos == start + 1 && at(start) == u'.')
            throw QStringLiteral("Syntax error");

        // A bare e following a number is implicit multiplication.
        if (at(pos) == u'e' || at(pos) == u'E') {
            qsizetype exponent = pos + 1;
            if (at(exponent) == u'+' || at(exponent) == u'-' || at(exponent) == u'\u2212')
                ++exponent;
            if (digit(at(exponent))) {
                pos = exponent + 1;
                while (digit(at(pos)))
                    ++pos;
            }
        }
        QString number = expr.mid(start, pos - start);
        number.replace(u'\u2212', u'-');
        return finite(number.toDouble());
    }

    static double squareRoot(double x)
    {
        if (x < 0)
            throw QStringLiteral("Math error");
        return std::sqrt(x);
    }

    double trig(const QString& name, double x) const
    {
        const bool degrees = mode == AngleMode::Degrees;
        const double quarter = degrees ? 90.0 : Pi / 2;
        const double reduced = std::remainder(x, 4 * quarter);
        // Let libm reduce large radian arguments at full precision.
        const bool snap = degrees || std::abs(x) <= 2 * Pi;
        const bool onYAxis = snap && std::abs(reduced) == quarter;
        const bool onXAxis = snap && (reduced == 0 || std::abs(reduced) == 2 * quarter);
        const double radians = degrees ? reduced * (Pi / 180) : x;
        if (name == QStringLiteral("sin"))
            return onXAxis ? 0 : onYAxis ? std::copysign(1.0, reduced) : std::sin(radians);
        if (name == QStringLiteral("cos"))
            return onYAxis ? 0 : onXAxis ? (reduced == 0 ? 1 : -1) : std::cos(radians);
        if (onYAxis)
            throw QStringLiteral("Math error");
        return onXAxis ? 0 : std::tan(radians);
    }

    double function(const QString& name, double x, bool hasSecond, double y) const
    {
        if (name == QStringLiteral("root")) {
            const bool odd = std::trunc(x) == x && std::fmod(std::abs(x), 2) == 1;
            if (!hasSecond)
                throw QStringLiteral("Syntax error");
            if (x == 0 || (y < 0 && !odd) || (y == 0 && x < 0))
                throw QStringLiteral("Math error");
            return std::copysign(std::pow(std::abs(y), 1 / x), y);
        }
        if (name == QStringLiteral("log")) {
            if (x <= 0 || (hasSecond && (x == 1 || y <= 0)))
                throw QStringLiteral("Math error");
            return hasSecond ? std::log(y) / std::log(x) : std::log10(x);
        }
        if (hasSecond)
            throw QStringLiteral("Syntax error");
        if (name == QStringLiteral("sqrt"))
            return squareRoot(x);
        if (name == QStringLiteral("cbrt"))
            return std::cbrt(x);
        if (name == QStringLiteral("abs"))
            return std::abs(x);
        if (name == QStringLiteral("exp"))
            return std::exp(x);
        if (name == QStringLiteral("ln")) {
            if (x <= 0)
                throw QStringLiteral("Math error");
            return std::log(x);
        }
        if (name == QStringLiteral("sin") || name == QStringLiteral("cos") || name == QStringLiteral("tan"))
            return trig(name, x);
        if (name == QStringLiteral("asin") || name == QStringLiteral("acos") || name == QStringLiteral("atan")) {
            if (name != QStringLiteral("atan") && std::abs(x) > 1)
                throw QStringLiteral("Math error");
            const double radians = name == QStringLiteral("asin") ? std::asin(x)
                                 : name == QStringLiteral("acos") ? std::acos(x) : std::atan(x);
            return mode == AngleMode::Degrees ? radians * (180 / Pi) : radians;
        }
        throw QStringLiteral("Unknown function: ") + name;
    }

    const QString& expr;
    AngleMode mode;
    double ans;
    qsizetype pos = 0;
};

} // namespace

CalcResult Calculator::evaluate(const QString& expr, AngleMode mode, double ans)
{
    try {
        return {true, Parser(expr, mode, ans).parse(), {}};
    } catch (const QString& error) {
        return {false, 0, error};
    }
}

QString Calculator::format(double v)
{
    // 15 significant digits: exact for integers up to 10^15 (so a result can be
    // reused without losing digits) while hiding binary noise like 0.1 + 0.2.
    return v == 0 ? QStringLiteral("0") : QString::number(v, 'g', 15);
}
