// tests/final/test_final.cpp — YOUR TEST SUITE (spec §8).
//
// You need at least 20 tests. The 8 examples below are given and count:
//   Memory  (4): heap, lru, bst, ctx
//   Policy  (2): pol x2
//   Skills  (2): graph, index
// Write at least 12 more of your own, covering the list in spec §8.
// Name tests <area>_<what> with the areas heap, lru, bst, ctx, pol, graph,
// index, so the summary groups them.
//
//   ./build/test_final              run everything
//   ./build/test_final lru_         only tests whose names start with lru_
//   ./build/test_final =lru_evicts_least_recently_used    one test, exactly
//   ./build/test_final --list       list test names
//
// If a sanitizer error (ASan/UBSan) aborts the run, the tests after it do
// not run: rerun the failing test alone with =its_name and read the FIRST
// stack frame that is in your own file.
//
// CHECK_EQ(a, b) prints both values when it fails (vectors too), so prefer
// it over CHECK(a == b).
//
// Helpers you can use (tests/test_helpers.h): TempDir, write_text,
// write_skill, FixedPolicy, ScriptedConfirmer, LinesInput, StringOutput,
// parse_ok, args1. ManualClock is in policy/policy.h.

#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order) {
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3}) h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr);   // "a" is now the most recent
    c.put("c", 3);                    // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},     // 0  protected
        {Role::User, 10, false},       // 1
        {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
        {Role::Tool, 10, false},       // 3  dropped 1st
        {Role::Assistant, 10, false},  // 4
        {Role::Tool, 10, false},       // 5  dropped 2nd
        {Role::User, 10, false},       // 6  recent: protected
        {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 50, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(p.total_tokens, std::size_t{50});
    CHECK(!p.over_budget);
}

// =========================================================================
// Policy — 2 examples
// =========================================================================

// Example 5 (pol): the sliding window. A request exactly `window` seconds
// after an allowed one no longer counts it.
TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock);   // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny);    // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* after_ptr = after.get();   // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0);     // never evaluated: the chain stopped at the Deny
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    g.add_edge("a", "b");   // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d");   // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a");   // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties) {
    SkillIndex ix;
    ix.add(0, "format numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(ix.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(ix.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(ix.postings("numbers") != nullptr);
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

namespace {

std::vector<std::uint64_t> inorder_ids(const MemoryIndex& t) {
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    return ids;
}

CommandRequest make_req(const std::string& program, std::vector<std::string> args = {}) {
    CommandRequest r;
    r.program = program;
    r.args = std::move(args);
    return r;
}

}

TEST(heap_empty_top_and_pop_throw) {
    MinHeap<int> h;
    bool threw = false;
    try { (void)h.top(); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { (void)h.pop(); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);

    h.push(7);
    CHECK_EQ(h.pop(), 7);
    CHECK(h.empty());
    threw = false;
    try { (void)h.pop(); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
}

TEST(heap_top_k_edge_cases) {
    std::vector<int> v{5, 1, 9, 3, 7};
    CHECK_EQ(top_k(v, 2), (std::vector<int>{9, 7}));
    CHECK(top_k(v, 0).empty());
    CHECK(top_k(std::vector<int>{}, 3).empty());
    CHECK_EQ(top_k(v, 5), (std::vector<int>{9, 7, 5, 3, 1}));
    CHECK_EQ(top_k(v, 50), (std::vector<int>{9, 7, 5, 3, 1}));
    CHECK_EQ(top_k(std::vector<int>{4, 4, 4, 2}, 2), (std::vector<int>{4, 4}));
}

TEST(heap_top_k_matches_full_sort) {
    std::mt19937 rng(309);
    for (int round = 0; round < 50; ++round) {
        std::vector<int> v(rng() % 200);
        for (int& x : v) x = static_cast<int>(rng() % 50);
        for (std::size_t k : {1u, 2u, 10u, 64u, 300u}) {
            std::vector<int> want = v;
            std::sort(want.begin(), want.end(), std::greater<int>());
            if (want.size() > k) want.resize(k);
            CHECK_EQ(top_k(v, k), want);
        }
    }
}

TEST(lru_get_refreshes_and_put_updates_in_place) {
    LruCache<std::string, int> c(3);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "b", "a"}));

    REQUIRE(c.get("a") != nullptr);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"a", "c", "b"}));

    c.put("b", 20);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"b", "a", "c"}));
    CHECK_EQ(c.size(), std::size_t{3});
    CHECK_EQ(c.stats().evictions, std::size_t{0});
    REQUIRE(c.get("b") != nullptr);
    CHECK_EQ(*c.get("b"), 20);

    CHECK(c.contains("c"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"b", "a", "c"}));

    c.put("d", 4);
    CHECK(!c.contains("c"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"d", "b", "a"}));
}

TEST(lru_capacity_zero_and_one) {
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    CHECK_EQ(zero.size(), std::size_t{0});
    CHECK(zero.get(1) == nullptr);
    CHECK_EQ(zero.stats().misses, std::size_t{1});
    CHECK_EQ(zero.stats().evictions, std::size_t{0});

    LruCache<int, int> one(1);
    one.put(1, 10);
    one.put(2, 20);
    CHECK(!one.contains(1));
    REQUIRE(one.get(2) != nullptr);
    CHECK_EQ(*one.get(2), 20);
    one.put(2, 21);
    CHECK_EQ(*one.get(2), 21);
    CHECK_EQ(one.stats().evictions, std::size_t{1});
    CHECK(one.erase(2));
    CHECK_EQ(one.size(), std::size_t{0});
    CHECK(one.keys_mru_to_lru().empty());
    one.put(3, 30);
    CHECK_EQ(one.keys_mru_to_lru(), (std::vector<int>{3}));
}

TEST(lru_erase_head_middle_tail) {
    LruCache<int, int> c(5);
    for (int k = 1; k <= 5; ++k) c.put(k, k);
    CHECK(c.erase(5));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{4, 3, 2, 1}));
    CHECK(c.erase(3));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{4, 2, 1}));
    CHECK(c.erase(1));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{4, 2}));
    CHECK(!c.erase(1));
    CHECK_EQ(c.size(), std::size_t{2});
    CHECK_EQ(c.stats().evictions, std::size_t{0});

    c.put(6, 6);
    c.put(7, 7);
    c.put(8, 8);
    c.put(9, 9);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{9, 8, 7, 6, 4}));
}

TEST(lru_stats_and_clear) {
    LruCache<std::string, std::string> c(2);
    CHECK(c.get("x") == nullptr);
    c.put("x", "1");
    c.put("y", "2");
    CHECK(c.get("x") != nullptr);
    CHECK(c.get("x") != nullptr);
    c.put("z", "3");
    CHECK(c.get("y") == nullptr);
    LruCache<std::string, std::string>::Stats s = c.stats();
    CHECK_EQ(s.hits, std::size_t{2});
    CHECK_EQ(s.misses, std::size_t{2});
    CHECK_EQ(s.evictions, std::size_t{1});

    c.clear();
    CHECK_EQ(c.size(), std::size_t{0});
    CHECK(c.keys_mru_to_lru().empty());
    CHECK_EQ(c.stats().hits, std::size_t{2});
    c.put("w", "4");
    CHECK(c.contains("w"));
}

TEST(bst_remove_leaf_and_one_child) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 20, 40, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, ""}));
    REQUIRE(t.remove(20));
    CHECK_EQ(inorder_ids(t), (std::vector<std::uint64_t>{30, 40, 50, 60, 70, 80}));
    REQUIRE(t.remove(30));
    CHECK_EQ(inorder_ids(t), (std::vector<std::uint64_t>{40, 50, 60, 70, 80}));
    CHECK_EQ(t.height(), std::size_t{3});
    CHECK(!t.remove(30));
    CHECK(!t.remove(999));
    CHECK_EQ(t.size(), std::size_t{5});
}

TEST(bst_two_children_successor_has_right_child) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 70, 60, 90, 80, 85}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    CHECK_EQ(inorder_ids(t), (std::vector<std::uint64_t>{50, 60, 80, 85, 90}));
    REQUIRE(t.find(85) != nullptr);
    CHECK_EQ(t.find(85)->text, std::string("m85"));
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{5});
}

TEST(bst_remove_root_until_empty) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 20, 40}) REQUIRE(t.insert(MemoryRecord{id, ""}));
    REQUIRE(t.remove(50));
    CHECK_EQ(inorder_ids(t), (std::vector<std::uint64_t>{20, 30, 40, 70}));
    REQUIRE(t.remove(70));
    CHECK_EQ(inorder_ids(t), (std::vector<std::uint64_t>{20, 30, 40}));

    while (t.size() > 0) {
        std::uint64_t first = inorder_ids(t).front();
        REQUIRE(t.remove(first));
    }
    CHECK_EQ(t.height(), std::size_t{0});
    CHECK(inorder_ids(t).empty());
    CHECK(!t.remove(20));
    REQUIRE(t.insert(MemoryRecord{5, "again"}));
    CHECK_EQ(t.size(), std::size_t{1});
}

TEST(bst_duplicate_insert_rejected) {
    MemoryIndex t;
    REQUIRE(t.insert(MemoryRecord{3, "first"}));
    CHECK(!t.insert(MemoryRecord{3, "second"}));
    CHECK_EQ(t.size(), std::size_t{1});
    REQUIRE(t.find(3) != nullptr);
    CHECK_EQ(t.find(3)->text, std::string("first"));
}

TEST(bst_in_order_and_height_by_hand) {
    // longest path is 8 10 14 12 13 so height should be 5
    MemoryIndex t;
    CHECK_EQ(t.height(), std::size_t{0});
    for (std::uint64_t id : {8, 4, 10, 2, 6, 14, 5, 12, 13}) REQUIRE(t.insert(MemoryRecord{id, ""}));
    CHECK_EQ(inorder_ids(t), (std::vector<std::uint64_t>{2, 4, 5, 6, 8, 10, 12, 13, 14}));
    CHECK_EQ(t.height(), std::size_t{5});
    t.clear();
    CHECK_EQ(t.size(), std::size_t{0});
    REQUIRE(t.insert(MemoryRecord{1, ""}));
    CHECK_EQ(t.height(), std::size_t{1});
}

TEST(bst_memory_store_end_to_end) {
    MemoryStore store;
    std::uint64_t a = store.remember("demo is on Dec 3");
    std::uint64_t b = store.remember("bring a laptop");
    std::uint64_t c = store.remember("the demo room is EB2");
    CHECK(store.forget(b));
    CHECK(!store.forget(b));
    std::vector<MemoryRecord> all = store.list();
    REQUIRE(all.size() == 2u);
    CHECK_EQ(all[0].id, a);
    CHECK_EQ(all[1].id, c);
    std::vector<MemoryRecord> hits = store.recall("demo", 5);
    REQUIRE(hits.size() == 2u);
    CHECK_EQ(hits[0].id, c);
}

TEST(pol_allowlist_exact_match) {
    AllowlistPolicy p({"ls", "git"});
    CHECK(p.evaluate(make_req("ls")).kind == Decision::Kind::Allow);
    CHECK(p.evaluate(make_req("git", {"status"})).kind == Decision::Kind::Allow);
    Decision d = p.evaluate(make_req("rm", {"x"}));
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("allowlist"));
    CHECK(!d.reason.empty());
    CHECK(p.evaluate(make_req("lsof")).kind == Decision::Kind::Deny);
    CHECK(p.evaluate(make_req("LS")).kind == Decision::Kind::Deny);
    CHECK(p.evaluate(make_req("")).kind == Decision::Kind::Deny);
}

TEST(pol_patterns_substring) {
    ArgumentPatternPolicy p({";", "rm -rf", ""});
    CHECK(p.evaluate(make_req("cat", {"a;", "rm", "b"})).kind == Decision::Kind::Deny);
    CHECK(p.evaluate(make_req("rm", {"-rf", "/"})).kind == Decision::Kind::Deny);
    Decision ok = p.evaluate(make_req("rm", {"-r", "dir"}));
    CHECK(ok.kind == Decision::Kind::Allow);
    CHECK_EQ(ok.policy, std::string("patterns"));
    CHECK(!ok.reason.empty());

    ArgumentPatternPolicy none({});
    CHECK(none.evaluate(make_req("anything")).kind == Decision::Kind::Allow);
}

TEST(pol_confirm_asks_listed_programs) {
    ConfirmPolicy p({"git", "make"});
    Decision d = p.evaluate(make_req("git", {"push"}));
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("confirm"));
    CHECK(!d.reason.empty());
    CHECK(p.evaluate(make_req("ls")).kind == Decision::Kind::Allow);
}

TEST(pol_rate_limit_records_only_allowed) {
    ManualClock clock(0);
    RateLimitPolicy p(2, 10.0, clock);
    CHECK(p.evaluate(make_req("ls")).kind == Decision::Kind::Allow);
    CHECK(p.evaluate(make_req("ls")).kind == Decision::Kind::Allow);
    for (int i = 0; i < 5; ++i) {
        clock.advance(1);
        Decision d = p.evaluate(make_req("ls"));
        CHECK(d.kind == Decision::Kind::Deny);
        CHECK_EQ(d.policy, std::string("ratelimit"));
    }
    CHECK_EQ(p.tracked(), std::size_t{2});
    clock.advance(5);
    CHECK(p.evaluate(make_req("ls")).kind == Decision::Kind::Allow);
    CHECK(p.evaluate(make_req("ls")).kind == Decision::Kind::Allow);
    CHECK(p.evaluate(make_req("ls")).kind == Decision::Kind::Deny);

    ManualClock c2(0);
    RateLimitPolicy zero(0, 10.0, c2);
    CHECK(zero.evaluate(make_req("ls")).kind == Decision::Kind::Deny);
    CHECK_EQ(zero.tracked(), std::size_t{0});
}

TEST(pol_rate_limit_memory_stays_bounded) {
    ManualClock clock(0);
    RateLimitPolicy p(3, 5.0, clock);
    for (int i = 0; i < 1000; ++i) {
        p.evaluate(make_req("ls"));
        clock.advance(0.5);
        CHECK(p.tracked() <= 3u);
    }
}

TEST(pol_chain_empty_and_all_allow) {
    PolicyChain empty;
    Decision d = empty.evaluate(make_req("ls"));
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("chain"));
    CHECK(!d.reason.empty());

    PolicyChain chain;
    CHECK(!chain.add(nullptr));
    CHECK_EQ(chain.size(), std::size_t{0});
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "a")));
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "b")));
    d = chain.evaluate(make_req("ls"));
    CHECK(d.kind == Decision::Kind::Allow);
    CHECK_EQ(d.policy, std::string("chain"));
    CHECK(!d.reason.empty());
}

TEST(pol_chain_deny_beats_earlier_ask) {
    auto later = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "later");
    FixedPolicy* later_ptr = later.get();
    PolicyChain chain;
    chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask"));
    chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Deny, "deny"));
    chain.add(std::move(later));
    Decision d = chain.evaluate(make_req("git"));
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("deny"));
    CHECK_EQ(later_ptr->calls, 0);
}

TEST(pol_nested_chain_keeps_leaf_name) {
    auto inner = std::make_unique<PolicyChain>();
    inner->add(std::make_unique<AllowlistPolicy>(std::vector<std::string>{"ls", "git"}));
    inner->add(std::make_unique<ConfirmPolicy>(std::vector<std::string>{"git"}));
    PolicyChain outer;
    outer.add(std::make_unique<ArgumentPatternPolicy>(std::vector<std::string>{";"}));
    outer.add(std::move(inner));

    Decision d = outer.evaluate(make_req("rm"));
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("allowlist"));

    d = outer.evaluate(make_req("git", {"status"}));
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("confirm"));

    d = outer.evaluate(make_req("ls"));
    CHECK(d.kind == Decision::Kind::Allow);

    d = outer.evaluate(make_req("ls", {";"}));
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("patterns"));
}

TEST(pol_default_chain_like_main) {
    ManualClock clock(0);
    PolicyChain chain;
    chain.add(std::make_unique<ArgumentPatternPolicy>(
        std::vector<std::string>{";", "|", "&", "`", "$(", ">", "<", "rm -rf", "sudo"}));
    chain.add(std::make_unique<AllowlistPolicy>(std::vector<std::string>{
        "ls", "cat", "echo", "grep", "wc", "head", "tail", "git", "make", "g++", "python3"}));
    chain.add(std::make_unique<ConfirmPolicy>(std::vector<std::string>{"git", "make", "g++", "python3"}));
    chain.add(std::make_unique<RateLimitPolicy>(5, 60.0, clock));

    CHECK_EQ(chain.evaluate(make_req("rm", {"x"})).policy, std::string("allowlist"));
    CHECK_EQ(chain.evaluate(make_req("cat", {"a", ">", "b"})).policy, std::string("patterns"));
    CHECK(chain.evaluate(make_req("make")).kind == Decision::Kind::Ask);
    for (int i = 0; i < 4; ++i) CHECK(chain.evaluate(make_req("ls")).kind == Decision::Kind::Allow);
    Decision d = chain.evaluate(make_req("ls"));
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("ratelimit"));
}

int main(int argc, char** argv) { return mt::run_all(argc, argv); }
