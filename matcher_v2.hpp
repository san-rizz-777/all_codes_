#ifndef MATCHER_V2_HPP
#define MATCHER_V2_HPP
#include "nfa.hpp"
#include <cstring>

struct MatchResult {
    bool matched;
    int start_pos;  // -1 if no match
    int end_pos;    // -1 if no match
    std::vector<std::pair<int, int>> captures;  // Group capture positions

    MatchResult() : matched(false), start_pos(-1), end_pos(-1) {}
};

class NfaMatcher {
public:
    NfaMatcher(State* start) : start_state(start) {}

    // Match: checks if the pattern matches starting from the beginning
    MatchResult match(std::string_view text);

    // Full match: checks if the pattern matches the entire string
    MatchResult fullmatch(std::string_view text);

    // Search: finds the first occurrence of the pattern in the text
    MatchResult search(std::string_view text);

private:
    State* start_state;

    struct Thread {
        State* state;
        std::vector<int> saved;  // Capture group positions

        Thread(State* s, int num_saves) : state(s), saved(num_saves, -1) {}
        Thread(State* s, const std::vector<int>& sv) : state(s), saved(sv) {}
    };

    // Add a state to the current list, following epsilon transitions
    void add_state(std::vector<Thread>& list, std::set<State*>& visited,
                   State* s, const std::vector<int>& saved,
                   int pos, bool at_start, bool at_end);

    // Check if a character matches a state's condition
    bool matches_char(State* s, char c);

    // Run the NFA simulation
    MatchResult run(std::string_view text, int start_pos, bool anchored_match);

    // Count the number of save slots needed
    int count_saves();
};

// Count the maximum save_id to determine array size
int NfaMatcher::count_saves() {
    int max_save = -1;
    std::set<State*> visited;
    std::stack<State*> stack;
    stack.push(start_state);

    while (!stack.empty()) {
        State* s = stack.top();
        stack.pop();

        if (!s || visited.count(s)) continue;
        visited.insert(s);

        if (s->type == StateType::SAVE && s->save_id > max_save) {
            max_save = s->save_id;
        }

        if (s->out) stack.push(s->out);
        if (s->out1) stack.push(s->out1);
    }

    return max_save + 1;  // +1 because save_id is 0-indexed
}

// Add a state to the list, following epsilon transitions recursively
void NfaMatcher::add_state(std::vector<Thread>& list, std::set<State*>& visited,
                           State* s, const std::vector<int>& saved, int pos,
                           bool at_start, bool at_end) {
    if (!s || visited.count(s)) return;

    switch (s->type) {
        case StateType::SPLIT: {
            // Mark as visited before recursing to prevent infinite loops
            visited.insert(s);
            // Follow both epsilon transitions
            add_state(list, visited, s->out, saved, pos, at_start, at_end);
            add_state(list, visited, s->out1, saved, pos, at_start, at_end);
            return;
        }

        case StateType::SAVE: {
            // Mark as visited before recursing
            visited.insert(s);
            // Update the saved position for this capture group
            std::vector<int> new_saved = saved;
            new_saved[s->save_id] = pos;
            add_state(list, visited, s->out, new_saved, pos, at_start, at_end);
            return;
        }

        case StateType::ANCHOR_START: {
            visited.insert(s);
            // Only follow if we're at the start
            if (at_start) {
                add_state(list, visited, s->out, saved, pos, at_start, at_end);
            }
            return;
        }

        case StateType::ANCHOR_END: {
            visited.insert(s);
            // Only follow if we're at the end
            if (at_end) {
                add_state(list, visited, s->out, saved, pos, at_start, at_end);
            }
            return;
        }

        default:
            // Add consuming states (CHAR, DOT, CHAR_CLASS, MATCH) to the list
            visited.insert(s);
            list.push_back(Thread(s, saved));
            return;
    }
}

// Check if a character matches the state's condition
bool NfaMatcher::matches_char(State* s, char c) {
    switch (s->type) {
        case StateType::CHAR:
            return s->c == c;

        case StateType::DOT:
            return c != '\n';  // Dot matches any character except newline

        case StateType::CHAR_CLASS: {
            bool in_range = false;
            for (const auto& range : s->ranges) {
                if (c >= range.lo && c <= range.hi) {
                    in_range = true;
                    break;
                }
            }
            return s->negated ? !in_range : in_range;
        }

        default:
            return false;
    }
}

// Run the NFA simulation starting from a given position
MatchResult NfaMatcher::run(std::string_view text, int start_pos, bool anchored_match) {
    int num_saves = count_saves();

    std::vector<Thread> clist, nlist;
    std::vector<int> initial_saved(num_saves, -1);

    // Initialize current list with start state
    bool at_start = (start_pos == 0);
    bool at_end = (start_pos == static_cast<int>(text.size()));

    std::set<State*> visited;
    add_state(clist, visited, start_state, initial_saved, start_pos, at_start, at_end);

    // Keep track of the first match found (leftmost, longest)
    MatchResult best_match;

    // Process each character position
    for (int i = start_pos; i <= static_cast<int>(text.size()); i++) {
        at_start = (i == 0);
        at_end = (i == static_cast<int>(text.size()));

        // Check for match states in current list
        for (auto& t : clist) {
            if (t.state->type == StateType::MATCH) {
                // Found a match
                if (!best_match.matched) {
                    best_match.matched = true;
                    best_match.start_pos = start_pos;
                    best_match.end_pos = i;

                    // Extract captures (pairs of start/end positions)
                    int num_groups = num_saves / 2;
                    best_match.captures.resize(num_groups);
                    for (int g = 0; g < num_groups; g++) {
                        best_match.captures[g] = {t.saved[g * 2], t.saved[g * 2 + 1]};
                    }

                    // For search, return first match immediately
                    if (!anchored_match) {
                        return best_match;
                    }
                } else if (i > best_match.end_pos) {
                    // Update to longer match (greedy)
                    best_match.end_pos = i;
                    int num_groups = num_saves / 2;
                    for (int g = 0; g < num_groups; g++) {
                        best_match.captures[g] = {t.saved[g * 2], t.saved[g * 2 + 1]};
                    }
                }
            }
        }

        // If we've processed all characters, stop
        if (i >= static_cast<int>(text.size())) break;

        char c = text[i];

        // Process each thread in the current list
        visited.clear();
        for (auto& t : clist) {
            State* s = t.state;

            // Handle consuming states
            if (matches_char(s, c)) {
                bool next_at_start = (i + 1 == 0);
                bool next_at_end = (i + 1 == static_cast<int>(text.size()));
                add_state(nlist, visited, s->out, t.saved, i + 1, next_at_start, next_at_end);
            }
        }

        // If no threads are active, we can stop early
        if (nlist.empty()) break;

        // Swap lists for next iteration
        clist.clear();
        std::swap(clist, nlist);
    }

    return best_match;
}

// Match: pattern must match from the beginning (but doesn't need to consume all)
MatchResult NfaMatcher::match(std::string_view text) {
    MatchResult result = run(text, 0, true);

    // For match(), the pattern must start at position 0
    if (result.matched && result.start_pos != 0) {
        result.matched = false;
        result.start_pos = -1;
        result.end_pos = -1;
        result.captures.clear();
    }

    return result;
}

// Full match: pattern must match the entire string exactly
MatchResult NfaMatcher::fullmatch(std::string_view text) {
    MatchResult result = run(text, 0, true);

    // For fullmatch(), must start at 0 and end at text.size()
    if (result.matched) {
        if (result.start_pos != 0 || result.end_pos != static_cast<int>(text.size())) {
            result.matched = false;
            result.start_pos = -1;
            result.end_pos = -1;
            result.captures.clear();
        }
    }

    return result;
}

// Search: find first occurrence of pattern in text
MatchResult NfaMatcher::search(std::string_view text) {
    // Try starting from each position
    for (int i = 0; i <= static_cast<int>(text.size()); i++) {
        MatchResult result = run(text, i, false);
        if (result.matched) {
            return result;
        }
    }

    return MatchResult();
}

#endif // MATCHER_HPP
