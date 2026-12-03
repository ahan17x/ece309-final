// src/memory/context_builder.cpp — YOU IMPLEMENT. Spec §4.4.

#include "memory/context_builder.h"
#include "util/min_heap.h"

ContextPlan select_context(const std::vector<ContextItem>& items,
                           std::size_t budget, std::size_t keep_recent) {
    std::size_t n = items.size();

    std::size_t total = 0;
    for (std::size_t i = 0; i < n; i++) total += items[i].tokens;

    std::vector<bool> keep(n, true);

    if (total > budget) {
        // last keep_recent items never get dropped
        std::size_t recent_start = 0;
        if (keep_recent < n) recent_start = n - keep_recent;

        // heap pops lowest rank first, ties go to the oldest
        MinHeap<std::pair<int, std::size_t>> heap;
        for (std::size_t i = 0; i < recent_start; i++) {
            if (items[i].role == Role::System || items[i].pinned) continue;
            heap.push({drop_rank(items[i].role), i});
        }

        while (total > budget && !heap.empty()) {
            std::size_t idx = heap.pop().second;
            keep[idx] = false;
            total -= items[idx].tokens;
        }
    }

    ContextPlan plan;
    for (std::size_t i = 0; i < n; i++) {
        if (keep[i]) plan.keep.push_back(i);
    }
    plan.total_tokens = total;
    plan.over_budget = (total > budget);
    return plan;
}
