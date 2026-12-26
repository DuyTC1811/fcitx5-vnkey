#pragma once
// Framework test toi gian, khong phu thuoc thu vien ngoai (build offline cho Debian/CI).
//
//   TEST(Suite, Name) { EXPECT_EQ(actual, expected); }
//
// - Moi TEST tu dang ky, main.cpp chay het (hoac loc theo tham so dong lenh).
// - EXPECT_* khong dung test khi sai: in ra moi loi trong cung mot test.
// - SCOPED_INFO(...) gan ngu canh vao loi (dung cho test dang bang).
#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace test {
    using TestFn = void (*)();

    struct TestCase {
        const char* suite;
        const char* name;
        TestFn fn;
    };

    inline std::vector<TestCase>& registry() {
        static std::vector<TestCase> tests;
        return tests;
    }

    struct Registrar {
        Registrar(const char* suite, const char* name, const TestFn fn) {
            registry().push_back({suite, name, fn});
        }
    };

    struct RunState {
        int checks = 0;
        int failedChecks = 0;
        std::vector<std::string> context;
    };

    inline RunState& state() {
        static RunState s;
        return s;
    }

    // ---- In gia tri khi so sanh sai ----
    inline std::string show(const std::string& s) {
        return '"' + s + '"';
    }

    inline std::string show(const char* s) {
        return show(std::string(s));
    }

    template <class T>
    std::string show(const T& v) {
        if constexpr (std::is_same_v<T, bool>) {
            return v ? "true" : "false";
        } else if constexpr (std::is_enum_v<T>) {
            return std::to_string(static_cast<long long>(std::to_underlying(v)));
        } else if constexpr (std::is_arithmetic_v<T>) {
            return std::to_string(v);
        } else {
            return toString(v); // tim qua ADL (vd: engine::toString(Edit))
        }
    }

    inline void fail(const char* file, const int line, const std::string& message) {
        ++state().failedChecks;
        std::printf("    %s:%d: %s\n", file, line, message.c_str());
        for (const auto& c: state().context) {
            std::printf("      khi: %s\n", c.c_str());
        }
    }

    template <class A, class E>
    void expectEq(const A& actual, const E& expected, const char* expr, const char* file, const int line) {
        ++state().checks;
        if (!(actual == expected)) {
            fail(file, line, std::string(expr) + "\n      thuc te:  " + show(actual) + "\n      mong doi: " + show(expected));
        }
    }

    inline void expectTrue(const bool value, const char* expr, const char* file, const int line) {
        ++state().checks;
        if (!value) {
            fail(file, line, std::string("mong doi dung: ") + expr);
        }
    }

    class ScopedInfo {
    public:
        explicit ScopedInfo(std::string info) {
            state().context.push_back(std::move(info));
        }
        ~ScopedInfo() {
            state().context.pop_back();
        }
        ScopedInfo(const ScopedInfo&) = delete;
        ScopedInfo& operator=(const ScopedInfo&) = delete;
    };
} // namespace test

#define TEST_CONCAT_(a, b) a##b
#define TEST_CONCAT(a, b)  TEST_CONCAT_(a, b)

#define TEST(suite, name)                                                                                              \
    static void test_##suite##_##name();                                                                               \
    static const test::Registrar registrar_##suite##_##name(#suite, #name, &test_##suite##_##name);                    \
    static void test_##suite##_##name()

#define EXPECT_EQ(actual, expected)                                                                                    \
    test::expectEq((actual), (expected), #actual " == " #expected, __FILE__, __LINE__)
#define EXPECT_TRUE(cond)  test::expectTrue(static_cast<bool>(cond), #cond, __FILE__, __LINE__)
#define EXPECT_FALSE(cond) test::expectTrue(!static_cast<bool>(cond), "!(" #cond ")", __FILE__, __LINE__)
#define SCOPED_INFO(info)  const test::ScopedInfo TEST_CONCAT(scopedInfo_, __LINE__)(info)
