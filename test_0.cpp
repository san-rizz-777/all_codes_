#include <iostream>
#include <iomanip>
#include<chrono>
#include "tokenizer.hpp"
#include "postfix.hpp"
#include "nfa_builder.hpp"
#include "matcher_v2.hpp"

using namespace std::chrono;
int count = 0;

void print_match_result(const std::string& pattern, const std::string& text,
                       const MatchResult& result, const std::string& test_type) {
    std::cout << "Pattern: " << std::setw(25) << std::left << pattern
              << " | Text: " << std::setw(30) << std::left << text;
    std::cout << " | " << test_type << ": " << (result.matched ? "✓" : "✗");

    if (result.matched) {
        std::cout << " [" << result.start_pos << "," << result.end_pos << ")";
        std::string matched_text = text.substr(result.start_pos,
                                               result.end_pos - result.start_pos);
        std::cout << " \"" << matched_text << "\"";

        if (!result.captures.empty()) {
            std::cout << " | Groups: ";
            for (size_t i = 0; i < result.captures.size(); i++) {
                auto [start, end] = result.captures[i];
                if (start >= 0 && end >= 0) {
                    std::cout << i << ":\""
                              << text.substr(start, end - start) << "\" ";
                }
            }
        }
    }
    std::cout << "\n";
}

void run_test(const std::string& pattern, const std::string& text,
              const std::string& test_type) {
                  count++;
    try {
        Tokenizer tokenizer(pattern);
        auto tokens = tokenizer.tokenize();
        auto postfix = PostfixConverter::convert(tokens);

        NfaBuilder builder;
        State* start = builder.build(postfix);

        NfaMatcher matcher(start);
        MatchResult result;

        if (test_type == "match") {
            result = matcher.match(text);
        } else if (test_type == "fullmatch") {
            result = matcher.fullmatch(text);
        } else if (test_type == "search") {
            result = matcher.search(text);
        }

        print_match_result(pattern, text, result, test_type);
    } catch (const std::exception& e) {
        std::cout << "Pattern: " << pattern << " | Text: " << text
                  << " | ERROR: " << e.what() << "\n";
    }
}

int main() {
    auto start1 = high_resolution_clock().now();
    std::cout << "=== BASIC LITERAL TESTS ===\n";
    run_test("abc", "abc", "fullmatch");
    run_test("abc", "abcd", "fullmatch");  // should fail
    run_test("abc", "abc", "match");
    run_test("abc", "abcd", "match");      // should pass (prefix match)
    run_test("abc", "xyzabc", "search");
    run_test("abc", "xyz", "search");      // should fail
    std::cout << "\n";

    std::cout << "=== DOT (.) TESTS ===\n";
    run_test("a.c", "abc", "fullmatch");
    run_test("a.c", "axc", "fullmatch");
    run_test("a.c", "a\nc", "fullmatch");  // should fail (dot doesn't match \n)
    run_test("...", "abc", "fullmatch");
    run_test("a.*c", "abc", "fullmatch");
    run_test("a.*c", "aXXXc", "fullmatch");
    std::cout << "\n";

    std::cout << "=== STAR (*) TESTS ===\n";
    run_test("a*", "", "fullmatch");
    run_test("a*", "a", "fullmatch");
    run_test("a*", "aaa", "fullmatch");
    run_test("a*b", "b", "fullmatch");
    run_test("a*b", "aaab", "fullmatch");
    run_test("ab*c", "ac", "fullmatch");
    run_test("ab*c", "abc", "fullmatch");
    run_test("ab*c", "abbbbc", "fullmatch");
    std::cout << "\n";

    std::cout << "=== PLUS (+) TESTS ===\n";
    run_test("a+", "", "fullmatch");       // should fail
    run_test("a+", "a", "fullmatch");
    run_test("a+", "aaa", "fullmatch");
    run_test("a+b", "ab", "fullmatch");
    run_test("a+b", "aaab", "fullmatch");
    run_test("ab+c", "ac", "fullmatch");   // should fail
    run_test("ab+c", "abc", "fullmatch");
    std::cout << "\n";

    std::cout << "=== QUESTION (?) TESTS ===\n";
    run_test("a?", "", "fullmatch");
    run_test("a?", "a", "fullmatch");
    run_test("a?", "aa", "fullmatch");     // should fail
    run_test("a?b", "b", "fullmatch");
    run_test("a?b", "ab", "fullmatch");
    run_test("colou?r", "color", "fullmatch");
    run_test("colou?r", "colour", "fullmatch");
    std::cout << "\n";

    std::cout << "=== ALTERNATION (|) TESTS ===\n";
    run_test("a|b", "a", "fullmatch");
    run_test("a|b", "b", "fullmatch");
    run_test("a|b", "c", "fullmatch");     // should fail
    run_test("cat|dog", "cat", "fullmatch");
    run_test("cat|dog", "dog", "fullmatch");
    run_test("cat|dog", "bird", "fullmatch"); // should fail
    run_test("a|b|c", "b", "fullmatch");
    std::cout << "\n";

    std::cout << "=== CHARACTER CLASS TESTS ===\n";
    run_test("[abc]", "a", "fullmatch");
    run_test("[abc]", "b", "fullmatch");
    run_test("[abc]", "d", "fullmatch");   // should fail
    run_test("[a-z]", "m", "fullmatch");
    run_test("[a-z]", "A", "fullmatch");   // should fail
    run_test("[0-9]", "5", "fullmatch");
    run_test("[0-9]+", "12345", "fullmatch");
    run_test("[a-zA-Z]", "a", "fullmatch");
    run_test("[a-zA-Z]", "Z", "fullmatch");
    std::cout << "\n";

    std::cout << "=== NEGATED CHARACTER CLASS TESTS ===\n";
    run_test("[^abc]", "d", "fullmatch");
    run_test("[^abc]", "a", "fullmatch");  // should fail
    run_test("[^0-9]", "a", "fullmatch");
    run_test("[^0-9]", "5", "fullmatch");  // should fail
    std::cout << "\n";

    std::cout << "=== ESCAPE SEQUENCE TESTS ===\n";
    run_test("\\d", "5", "fullmatch");
    run_test("\\d", "a", "fullmatch");     // should fail
    run_test("\\d+", "12345", "fullmatch");
    run_test("\\w", "a", "fullmatch");
    run_test("\\w", "_", "fullmatch");
    run_test("\\w+", "hello_world123", "fullmatch");
    run_test("\\s", " ", "fullmatch");
    run_test("\\s", "\t", "fullmatch");
    run_test("\\D", "a", "fullmatch");
    run_test("\\D", "5", "fullmatch");     // should fail
    std::cout << "\n";

    std::cout << "=== ANCHOR TESTS ===\n";
    run_test("^hello", "hello world", "match");
    run_test("^hello", "say hello", "match");  // should fail
    run_test("world$", "hello world", "search");
    run_test("world$", "world hello", "search"); // should fail
    run_test("^hello$", "hello", "fullmatch");
    run_test("^hello$", "hello world", "fullmatch"); // should fail
    std::cout << "\n";

    std::cout << "=== QUANTIFIER {m,n} TESTS ===\n";
    run_test("a{3}", "aaa", "fullmatch");
    run_test("a{3}", "aa", "fullmatch");   // should fail
    run_test("a{3}", "aaaa", "fullmatch"); // should fail
    run_test("a{2,4}", "a", "fullmatch");  // should fail
    run_test("a{2,4}", "aa", "fullmatch");
    run_test("a{2,4}", "aaa", "fullmatch");
    run_test("a{2,4}", "aaaa", "fullmatch");
    run_test("a{2,4}", "aaaaa", "fullmatch"); // should fail
    run_test("a{2,}", "aa", "fullmatch");
    run_test("a{2,}", "aaaaa", "fullmatch");
    run_test("\\d{3}", "123", "fullmatch");
    run_test("\\d{3}", "12", "fullmatch"); // should fail
    std::cout << "\n";

    std::cout << "=== CAPTURE GROUP TESTS ===\n";
    run_test("(abc)", "abc", "fullmatch");
    run_test("(a)(b)(c)", "abc", "fullmatch");
    run_test("(a+)(b+)", "aaabbb", "fullmatch");
    run_test("(\\d{3})-(\\d{2})", "123-45", "fullmatch");
    run_test("(\\w+)@(\\w+)", "user@example", "fullmatch");
    run_test("((a)(b))", "ab", "fullmatch");  // nested groups
    std::cout << "\n";

    std::cout << "=== COMPLEX PATTERN TESTS ===\n";
    run_test("a.*b", "axxxxxb", "fullmatch");
    run_test("[a-z]+@[a-z]+\\.[a-z]+", "test@example.com", "fullmatch");
    run_test("\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}",
             "192.168.1.1", "fullmatch");
    run_test("(https?://)?(www\\.)?[a-z]+\\.[a-z]+",
             "www.example.com", "fullmatch");
    run_test("\\w+\\s+\\w+", "hello world", "fullmatch");
    std::cout << "\n";

    std::cout << "=== SEARCH TESTS ===\n";
    run_test("abc", "xyzabcdef", "search");
    run_test("\\d+", "Price is 299 dollars", "search");
    run_test("[a-z]+", "123abc456", "search");
    run_test("\\w+@\\w+", "Contact: user@example for info", "search");
    run_test("a.*b", "start a middle b end", "search");
    run_test("\\d{2,4}", "Year 2024", "search");
    std::cout << "\n";

    std::cout << "=== GREEDY vs NON-GREEDY (showing greedy behavior) ===\n";
    run_test("a.*a", "abracadabra", "fullmatch");
    run_test("<.*>", "<tag>content</tag>", "fullmatch");
    std::cout << "\n";

    std::cout << "=== EDGE CASES ===\n";
    run_test("", "", "fullmatch");
    run_test("a*", "", "fullmatch");
    run_test("(a|b)*", "", "fullmatch");
    run_test("a{0,3}", "", "fullmatch");
    run_test(".*", "anything", "fullmatch");
    run_test("[a-z]*", "", "fullmatch");
    std::cout << "\n";
    auto end1 = high_resolution_clock().now();

    auto duration = duration_cast<milliseconds>(end1-start1);
    std::cout<<duration.count()<<" ms\n";
    std::cout<<"No. of tests:- "<<count<<"\n";

    return 0;
}

// Compile with:
// g++ -std=c++20 -O2 -Wall -Wextra test_matcher.cpp tokenizer.cpp postfix.cpp nfa_builder.cpp -o test_matcher
// ./test_matcher
