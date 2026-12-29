#include "sks/core/OwnerId.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

namespace {

int gFailures = 0;

void check(bool condition, std::string_view expr, int line) {
    if (!condition) {
        std::cerr << "FAIL line " << line << ": " << expr << '\n';
        ++gFailures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void testValidParse() {
    using sks::core::OwnerId::parse;
    using sks::core::OwnerKind;

    const auto pub = parse("public");
    CHECK(pub.kind == OwnerKind::Public);
    CHECK(pub.raw == "public");
    CHECK(pub.payload.empty());

    const auto p = parse("p:2535412345678901");
    CHECK(p.kind == OwnerKind::Player);
    CHECK(p.raw == "p:2535412345678901");
    CHECK(p.payload == "2535412345678901");

    const auto t = parse("t:1a2b3c4d");
    CHECK(t.kind == OwnerKind::Team);
    CHECK(t.raw == "t:1a2b3c4d");
    CHECK(t.payload == "1a2b3c4d");

    const auto s = parse("s:spawn_01-main");
    CHECK(s.kind == OwnerKind::Server);
    CHECK(s.raw == "s:spawn_01-main");
    CHECK(s.payload == "spawn_01-main");

    const auto sNum = parse("s:0");
    CHECK(sNum.kind == OwnerKind::Server);
    CHECK(sNum.payload == "0");

    const auto pSym = parse("p:user_1-2.3");
    CHECK(pSym.kind == OwnerKind::Player);
    CHECK(pSym.payload == "user_1-2.3");
}

void testInvalidParse() {
    using sks::core::OwnerId::parse;
    using sks::core::OwnerKind;

    const std::string_view kInvalids[] = {
        "",
        "p",
        "t",
        "s",
        "p:",
        "t:",
        "s:",
        "x:abc",
        "P:123",
        "T:123",
        "S:spawn",
        "Public",
        "PUBLIC",
        "public ",
        " public",
        "p:a:b",
        "t:a:b",
        "s:a:b",
        "p:a b",
        "p:a\tb",
        "p:a\nb",
        "p:a\rb",
        "p:\x01x",
        "p:\x1fx",
        "p:\x7fx",
        "t:a b",
        "t:a\nb",
        "t:\x07x",
        "s:ABC",
        "s:Spawn",
        "s:a.b",
        "s:a/b",
        "s:a b",
        "s:a\tb",
        "s:a\x01",
        "p::",
        "t:t:123",
    };

    for (std::string_view sv : kInvalids) {
        const auto view = parse(sv);
        CHECK(view.kind == OwnerKind::Invalid);
        CHECK(view.raw == sv);
        CHECK(view.payload.empty());
    }

    // Embedded NUL control character
    const std::string_view nulPayload("p:a\0b", 5);
    const auto             nulView = parse(nulPayload);
    CHECK(nulView.kind == OwnerKind::Invalid);
    CHECK(nulView.raw == nulPayload);
    CHECK(nulView.payload.empty());

    const std::string_view nulServer("s:a\0b", 5);
    CHECK(parse(nulServer).kind == OwnerKind::Invalid);
}

void testBuilders() {
    using sks::core::OwnerId::parse;
    using sks::core::OwnerId::player;
    using sks::core::OwnerId::server;
    using sks::core::OwnerId::team;
    using sks::core::OwnerKind;

    const std::string p = player("2535412345678901");
    CHECK(p == "p:2535412345678901");
    CHECK(parse(p).kind == OwnerKind::Player);
    CHECK(parse(p).payload == "2535412345678901");

    const std::string t = team("1a2b3c4d");
    CHECK(t == "t:1a2b3c4d");
    CHECK(parse(t).kind == OwnerKind::Team);
    CHECK(parse(t).payload == "1a2b3c4d");

    const std::string s = server("global-1_a");
    CHECK(s == "s:global-1_a");
    CHECK(parse(s).kind == OwnerKind::Server);
    CHECK(parse(s).payload == "global-1_a");
}

void testMatchesPlayer() {
    using sks::core::OwnerId::matchesPlayer;

    CHECK(matchesPlayer("p:2535412345678901", "2535412345678901"));
    CHECK(matchesPlayer("p:a", "a"));

    CHECK(!matchesPlayer("p:", ""));
    CHECK(!matchesPlayer("", ""));
    CHECK(!matchesPlayer("p:123", ""));
    CHECK(!matchesPlayer("", "123"));

    CHECK(!matchesPlayer("p:2535412345678901", "2535412345678902"));
    CHECK(!matchesPlayer("p:2535412345678901", "253541234567890"));
    CHECK(!matchesPlayer("p:253541234567890", "2535412345678901"));
    CHECK(!matchesPlayer("p:abc", "ABC"));

    CHECK(!matchesPlayer("t:2535412345678901", "2535412345678901"));
    CHECK(!matchesPlayer("s:2535412345678901", "2535412345678901"));
    CHECK(!matchesPlayer("P:2535412345678901", "2535412345678901"));
    CHECK(!matchesPlayer("public", "public"));
    CHECK(!matchesPlayer("p:public", "p:public"));
}

} // namespace

int main() {
    testValidParse();
    testInvalidParse();
    testBuilders();
    testMatchesPlayer();

    if (gFailures != 0) {
        std::cerr << gFailures << " check(s) failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "All OwnerId tests passed.\n";
    return EXIT_SUCCESS;
}
