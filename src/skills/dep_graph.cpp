// src/skills/dep_graph.cpp — YOU IMPLEMENT. Spec §6.2.

#include "skills/dep_graph.h"

#include <algorithm>
#include <queue>
#include <utility>

bool DepGraph::add_node(const std::string& name) {
    if (has_node(name)) return false;
    requires_[name] = std::vector<std::string>();
    return true;
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    auto it = requires_.find(from);
    if (it == requires_.end()) return false;

    std::vector<std::string>& reqs = it->second;
    for (std::size_t i = 0; i < reqs.size(); i++) {
        if (reqs[i] == to) return false;
    }
    reqs.push_back(to);
    required_by_[to].push_back(from);
    return true;
}

bool DepGraph::has_node(const std::string& name) const {
    return requires_.find(name) != requires_.end();
}

std::size_t DepGraph::node_count() const noexcept {
    return requires_.size();
}

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    static const std::vector<std::string> kNone;
    auto it = requires_.find(name);
    if (it == requires_.end()) return kNone;
    return it->second;
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {
    if (!has_node(root)) {
        *error = "unknown: " + root;
        return false;
    }
    out->clear();
    std::unordered_map<std::string, Color> color;
    std::vector<std::string> path;
    return dfs(root, color, path, out, error);
}

bool DepGraph::dfs(const std::string& node, std::unordered_map<std::string, Color>& color,
                   std::vector<std::string>& path, std::vector<std::string>* out,
                   std::string* error) const {
    color[node] = Gray;
    path.push_back(node);

    const std::vector<std::string>& reqs = requires_.find(node)->second;
    for (const std::string& next : reqs) {
        if (!has_node(next)) {
            *error = "missing: " + next + " (required by " + node + ")";
            return false;
        }

        Color c = White;
        if (color.count(next) > 0) c = color[next];

        if (c == Gray) {
            std::string msg = "cycle: ";
            bool in_cycle = false;
            for (const std::string& p : path) {
                if (p == next) in_cycle = true;
                if (in_cycle) msg += p + " -> ";
            }
            msg += next;
            *error = msg;
            return false;
        } else if (c == White) {
            if (!dfs(next, color, path, out, error)) return false;
        }
        // black means already finished (diamond case), not a cycle
    }

    color[node] = Black;
    path.pop_back();
    out->push_back(node);
    return true;
}

std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    std::unordered_map<std::string, int> dist;
    std::queue<std::string> q;
    dist[name] = 0;
    q.push(name);

    std::vector<std::pair<int, std::string>> found;
    while (!q.empty()) {
        std::string cur = q.front();
        q.pop();

        auto it = required_by_.find(cur);
        if (it == required_by_.end()) continue;

        for (const std::string& dep : it->second) {
            if (dist.count(dep) > 0) continue;
            dist[dep] = dist[cur] + 1;
            found.push_back({dist[dep], dep});
            q.push(dep);
        }
    }

    // pair sort does distance first then name
    std::sort(found.begin(), found.end());

    std::vector<std::string> result;
    for (std::size_t i = 0; i < found.size(); i++) {
        result.push_back(found[i].second);
    }
    return result;
}
