// src/skills/skill_index.cpp — YOU IMPLEMENT. Spec §6.3.

#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"

#include <utility>

// a ranks lower if its score is lower, or same score but bigger doc id
static bool ranks_lower(const std::pair<std::size_t, std::size_t>& a,
                        const std::pair<std::size_t, std::size_t>& b) {
    if (a.first != b.first) return a.first < b.first;
    return a.second > b.second;
}

void SkillIndex::add(std::size_t doc_id, std::string_view text) {
    std::vector<std::string> words = unique_tokens(text);
    for (const std::string& w : words) {
        postings_[w].push_back(doc_id);
    }
}

const std::vector<std::size_t>* SkillIndex::postings(std::string_view word) const {
    auto it = postings_.find(std::string(word));
    if (it == postings_.end()) return nullptr;
    return &it->second;
}

std::size_t SkillIndex::word_count() const noexcept {
    return postings_.size();
}

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const {
    std::vector<std::size_t> result;
    if (k == 0) return result;

    std::unordered_map<std::size_t, std::size_t> scores;
    std::vector<std::string> words = unique_tokens(query);
    for (const std::string& w : words) {
        auto it = postings_.find(w);
        if (it == postings_.end()) continue;
        for (std::size_t doc : it->second) {
            scores[doc]++;
        }
    }

    std::vector<std::pair<std::size_t, std::size_t>> ranked;
    for (const auto& entry : scores) {
        ranked.push_back({entry.second, entry.first});
    }

    std::vector<std::pair<std::size_t, std::size_t>> best = top_k(ranked, k, ranks_lower);
    for (const auto& p : best) {
        result.push_back(p.second);
    }
    return result;
}
