#include <QtTest>

#include <cmath>
#include <limits>

#include "models/Calculator.h"

class CalculatorTests : public QObject {
    Q_OBJECT

private slots:
    void evaluates_data()
    {
        QTest::addColumn<QString>("expression");
        QTest::addColumn<bool>("degrees");
        QTest::addColumn<double>("expected");
        const auto row = [](const char* name, const QString& expression, double expected,
                            bool degrees = true) {
            QTest::newRow(name) << expression << degrees << expected;
        };
        const double pi = std::acos(-1.0);
        row("arithmetic", QStringLiteral(" 2 + 3*4 - 8/2 "), 10);
        row("parentheses", QStringLiteral("(2+3)*4"), 20);
        row("unary", QStringLiteral("+--3 - -2"), 5);
        row("right-associative power", QStringLiteral("2^3^2"), 512);
        row("power before unary", QStringLiteral("-2^2"), -4);
        row("grouped negative base", QStringLiteral("(-2)^2"), 4);
        row("negative exponent", QStringLiteral("2^-2"), .25);
        row("decimal forms", QStringLiteral(".5 + 1.25 + 2."), 3.75);
        row("scientific notation", QStringLiteral("1.5e3 * 2E-4 + 1E+0"), 1.3);
        row("zero factorial", QStringLiteral("0!"), 1);
        row("factorial before power", QStringLiteral("3!^2"), 36);
        row("factorial before unary", QStringLiteral("-3!"), -6);
        row("factorial limit", QStringLiteral("170!"), 7.257415615307999e306);
        row("standalone percent", QStringLiteral("12.5%"), .125);
        row("relative addition", QStringLiteral("200+10%"), 220);
        row("relative subtraction", QStringLiteral("200-10%"), 180);
        row("chained relative percentages", QStringLiteral("200+10%-10%"), 198);
        row("percent product", QStringLiteral("200*10%"), 20);
        row("percent quotient", QStringLiteral("20/10%"), 200);
        row("implicit pi", QStringLiteral("2pi"), 2 * pi);
        row("implicit e", QStringLiteral("2e"), 2 * std::exp(1.0));
        row("implicit group", QStringLiteral("2(3)"), 6);
        row("adjacent groups", QStringLiteral("(1+2)(3+4)"), 21);
        row("implicit function", QStringLiteral("3sqrt(4)"), 6);
        row("previous answer", QStringLiteral("2Ans"), 14);
        row("unicode operators", QStringLiteral("\u03c0\u00d72\u00f72\u2212\u221a(4)"), pi - 2);
        row("unicode prefix", QStringLiteral("2\u221a9 + \u221a16*3"), 18);
        row("sine degrees", QStringLiteral("SiN(30)"), .5);
        row("cosine degrees", QStringLiteral("cos(60)"), .5);
        row("tangent degrees", QStringLiteral("tan(45)"), 1);
        row("sine exact zero", QStringLiteral("sin(180)"), 0);
        row("cosine exact zero", QStringLiteral("cos(90)"), 0);
        row("tangent exact zero", QStringLiteral("tan(-360)"), 0);
        row("sine radians", QStringLiteral("sin(pi/2)"), 1, false);
        row("cosine radians", QStringLiteral("cos(pi)"), -1, false);
        row("tangent radians", QStringLiteral("tan(pi/4)"), 1, false);
        const volatile double largeAngle = 1e100; // Use the same runtime math library.
        row("large radian argument", QStringLiteral("sin(1e100)"), std::sin(largeAngle), false);
        row("arcsine degrees", QStringLiteral("asin(.5)"), 30);
        row("arccosine degrees", QStringLiteral("acos(.5)"), 60);
        row("arctangent degrees", QStringLiteral("atan(1)"), 45);
        row("arcsine radians", QStringLiteral("asin(.5)"), pi / 6, false);
        row("arccosine radians", QStringLiteral("acos(.5)"), pi / 3, false);
        row("arctangent radians", QStringLiteral("atan(1)"), pi / 4, false);
        row("square root", QStringLiteral("sqrt(81)"), 9);
        row("cube root", QStringLiteral("cbrt(-27)"), -3);
        row("nth root", QStringLiteral("root(4,81)"), 3);
        row("odd root of negative", QStringLiteral("root(3,-125)"), -5);
        row("common logarithm", QStringLiteral("log(1000)"), 3);
        row("custom logarithm", QStringLiteral("log(2,root(2,64))"), 3);
        row("natural logarithm", QStringLiteral("ln(e)"), 1);
        row("absolute value", QStringLiteral("abs(-3)"), 3);
        row("exponential", QStringLiteral("exp(2)"), std::exp(2.0));
    }

    void evaluates()
    {
        QFETCH(QString, expression);
        QFETCH(bool, degrees);
        QFETCH(double, expected);
        const CalcResult result = Calculator::evaluate(
            expression, degrees ? AngleMode::Degrees : AngleMode::Radians, 7);
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.error.isEmpty());
        if (expected == 0)
            QCOMPARE(result.value, 0.0);
        else
            QCOMPARE(result.value, expected);
    }

    void reportsErrors_data()
    {
        QTest::addColumn<QString>("expression");
        QTest::addColumn<QString>("error");
        const auto row = [](const char* name, const QString& expression, const char* error) {
            QTest::newRow(name) << expression << QString::fromLatin1(error);
        };
        row("division by zero", QStringLiteral("1/(2-2)"), "Division by zero");
        row("negative factorial", QStringLiteral("(-1)!"), "Math error");
        row("fractional factorial", QStringLiteral("1.5!"), "Math error");
        row("factorial too large", QStringLiteral("171!"), "Math error");
        row("negative square root", QStringLiteral("sqrt(-1)"), "Math error");
        row("even root of negative", QStringLiteral("root(2,-4)"), "Math error");
        row("zeroth root", QStringLiteral("root(0,4)"), "Math error");
        row("log base one", QStringLiteral("log(1,2)"), "Math error");
        row("negative log argument", QStringLiteral("log(2,-1)"), "Math error");
        row("ln zero", QStringLiteral("ln(0)"), "Math error");
        row("asin out of range", QStringLiteral("asin(2)"), "Math error");
        row("acos out of range", QStringLiteral("acos(-2)"), "Math error");
        row("undefined tangent", QStringLiteral("tan(90)"), "Math error");
        row("fractional power of negative", QStringLiteral("(-2)^.5"), "Math error");
        row("empty", QString(), "Syntax error");
        row("missing operand", QStringLiteral("2+"), "Syntax error");
        row("invalid decimal", QStringLiteral("1..2"), "Syntax error");
        row("missing argument", QStringLiteral("root(3)"), "Syntax error");
        row("extra argument", QStringLiteral("sin(1,2)"), "Syntax error");
        row("unknown function", QStringLiteral("foo(1)"), "Unknown function: foo");
        row("missing closing parenthesis", QStringLiteral("(2+3"), "Mismatched parentheses");
        row("extra closing parenthesis", QStringLiteral("2+3)"), "Mismatched parentheses");
        row("literal overflow", QStringLiteral("1e999"), "Result too large");
        row("arithmetic overflow", QStringLiteral("1e308*2"), "Result too large");
        row("function overflow", QStringLiteral("exp(1000)"), "Result too large");
        row("deep nesting", QString(1000, u'(') + u'1' + QString(1000, u')'), "Syntax error");
        row("deep powers", QStringLiteral("2^").repeated(1000) + u'1', "Syntax error");
    }

    void reportsErrors()
    {
        QFETCH(QString, expression);
        QFETCH(QString, error);
        const CalcResult result = Calculator::evaluate(expression, AngleMode::Degrees);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, error);
    }

    void defaultAndNonFiniteAnswer()
    {
        const CalcResult defaultAns = Calculator::evaluate(QStringLiteral("ans"), AngleMode::Radians);
        QVERIFY(defaultAns.ok);
        QCOMPARE(defaultAns.value, 0.0);

        const CalcResult nan = Calculator::evaluate(QStringLiteral("ans"), AngleMode::Radians,
                                                     std::numeric_limits<double>::quiet_NaN());
        QVERIFY(!nan.ok);
        QCOMPARE(nan.error, QStringLiteral("Result too large"));
    }

    void formats()
    {
        QCOMPARE(Calculator::format(-0.0), QStringLiteral("0"));
        QCOMPARE(Calculator::format(12.3400), QStringLiteral("12.34"));
        QCOMPARE(Calculator::format(12.0), QStringLiteral("12"));
        QCOMPARE(Calculator::format(1.234567890126), QStringLiteral("1.234567890126"));
        QCOMPARE(Calculator::format(1000000000001.0), QStringLiteral("1000000000001"));
        QCOMPARE(Calculator::format(Calculator::evaluate("0.1+0.2", AngleMode::Radians).value),
                 QStringLiteral("0.3"));
        QCOMPARE(Calculator::format(1.25e30), QStringLiteral("1.25e+30"));
        QCOMPARE(Calculator::format(-2.5e-20), QStringLiteral("-2.5e-20"));
    }
};

QTEST_GUILESS_MAIN(CalculatorTests)
#include "tst_calculator.moc"
