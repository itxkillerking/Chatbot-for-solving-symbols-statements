#include "ProofSolver.h"
#include <iostream>
#include <sstream>
#include <vector>
#include <algorithm>
#include <string>
#include <deque>
#include <map>
#include <set>
#include <tuple>
#include <chrono>

// ================= STRUCT =================
struct Derivation {
    std::string stmt;
    std::string rule;
    std::string explanation;
    std::vector<std::string> parents;
};

// ================= HELPERS =================
size_t findMainOp(const std::string& s, const std::string& op) {
    int depth = 0;
    for (size_t i = 0; i < s.length(); ++i) {
        if (s[i] == '(') depth++;
        else if (s[i] == ')') depth--;
        else if (depth == 0 && s.substr(i, op.length()) == op) return i;
    }
    return std::string::npos;
}

std::string wrap(std::string s) {
    if (findMainOp(s, "->") != std::string::npos || findMainOp(s, "V") != std::string::npos || 
        findMainOp(s, "^") != std::string::npos || findMainOp(s, "<->") != std::string::npos) 
        return "(" + s + ")";
    return s;
}

std::string unwrap(std::string s) {
    while (s.size() >= 2 && s.front() == '(' && s.back() == ')') {
        int depth = 0; bool isOuter = true;
        for (size_t i = 0; i < s.size() - 1; ++i) {
            if (s[i] == '(') depth++; else if (s[i] == ')') depth--;
            if (depth == 0) { isOuter = false; break; }
        }
        if (isOuter) s = s.substr(1, s.size() - 2); else break;
    }
    return s;
}

// ================= NATURAL LANGUAGE PARSER & GRAMMAR FIXER =================
std::string ProofSolver::normalize(std::string input) {
    std::string res = input;
    
    // 1. Convert to Lowercase
    std::transform(res.begin(), res.end(), res.begin(), ::tolower);

    // 2. Remove leading OCR garbage
    while (!res.empty() && (isdigit(res[0]) || res[0] == '.' || res[0] == 'L' || res[0] == 'l')) res.erase(0, 1);

    auto replaceAll = [&](std::string& s, const std::string& f, const std::string& t) {
        size_t p = 0;
        while ((p = s.find(f, p)) != std::string::npos) {
            s.replace(p, f.size(), t); p += t.size();
        }
    };

    // 3. LOGIC MAPPING (English -> Symbols)
    replaceAll(res, "if and only if", "<->");
    replaceAll(res, "is equivalent to", "<->");
    replaceAll(res, "iff", "<->");
    
    replaceAll(res, "implies", "->");
    replaceAll(res, "only if", "->"); 
    replaceAll(res, "if ", "");       
    replaceAll(res, "then", "->");
    
    replaceAll(res, "therefore", "|");
    replaceAll(res, "hence", "|");
    replaceAll(res, "thus", "|");
    replaceAll(res, "so", "|"); // Handles "so it snows"
    
    replaceAll(res, " and ", "^");
    replaceAll(res, " but ", "^");     
    replaceAll(res, " or ", "v");
    replaceAll(res, "either ", "");    
    
    replaceAll(res, "it is not the case that ", "~");
    replaceAll(res, "it is false that ", "~");
    replaceAll(res, "not ", "~");
    
    // 4. GRAMMAR STANDARDIZATION (The Fix for "Rains" vs "Raining")
    // Stemming common words so logical variables match
    replaceAll(res, "raining", "rain");
    replaceAll(res, "rains", "rain");
    replaceAll(res, "snowing", "snow");
    replaceAll(res, "snows", "snow");
    replaceAll(res, "working", "work");
    replaceAll(res, "works", "work");
    
    // Remove filler words to isolate the variables
    // (We add spaces to ensure we don't delete parts of words like 'th' in 'therefore', though we already mapped therefore)
    replaceAll(res, " it ", " ");
    replaceAll(res, " is ", " ");
    replaceAll(res, " a ", " ");
    replaceAll(res, " the ", " ");

    // 5. Symbol Cleanup
    replaceAll(res, "~>", "->"); replaceAll(res, "-->", "->"); 
    replaceAll(res, "∧", "^"); replaceAll(res, "·", "^");
    replaceAll(res, "∨", "v"); replaceAll(res, "¬", "~");
    
    // 6. Final Clean
    res.erase(std::remove_if(res.begin(), res.end(), ::isspace), res.end());
    std::transform(res.begin(), res.end(), res.begin(), ::toupper); 
    
    return res;
}

std::string ProofSolver::clean(std::string s) { return s; }

// ================= SOLVER ENGINE =================
std::string ProofSolver::solveSingleProblem(std::string input) {
    input = normalize(input);
    std::string target = "";
    std::vector<std::string> facts;

    size_t pipe = input.find("|");
    size_t eq = input.find("<->");

    if (pipe != std::string::npos) {
        std::string pre = input.substr(0, pipe);
        target = unwrap(input.substr(pipe + 1));
        std::stringstream ss(pre);
        std::string segment;
        while(std::getline(ss, segment, ',')) if(!segment.empty()) facts.push_back(unwrap(segment));
    } else if (eq != std::string::npos) {
        facts.push_back(unwrap(input.substr(0, eq)));
        target = unwrap(input.substr(eq + 3));
    } else {
        facts.push_back(unwrap(input));
        target = "???";
    }

    std::deque<std::string> q;
    std::set<std::string> seen;
    std::map<std::string, Derivation> history;

    for (const auto& f : facts) {
        q.push_back(f); seen.insert(f);
        history[f] = {f, "Given", "Premise", {}};
    }

    bool found = false;
    auto startTime = std::chrono::high_resolution_clock::now();

    while (!q.empty()) {
        auto now = std::chrono::high_resolution_clock::now();
        if (std::chrono::duration_cast<std::chrono::seconds>(now - startTime).count() > 15) break;

        std::string cur = q.front(); q.pop_front();
        if (cur == target) { found = true; break; }
        if (cur.size() > 100) continue; 

        auto addMove = [&](std::string r, std::string name, std::string why, std::vector<std::string> p, bool highPriority) {
            if (seen.find(r) == seen.end()) {
                seen.insert(r);
                history[r] = {r, name, why, p};
                if (r == target) found = true;
                if (highPriority) q.push_front(r); else q.push_back(r);
            }
        };

        size_t imp = findMainOp(cur, "->");
        size_t land = findMainOp(cur, "^");
        size_t lor = findMainOp(cur, "V");
        size_t leq = findMainOp(cur, "<->");

        if (target != "???") {
            std::string negCur = "~" + wrap(cur);
            if (cur.size() > 0 && cur[0] == '~') negCur = unwrap(cur.substr(1));
            if (seen.count(negCur)) {
                std::string step1 = wrap(cur) + "V" + wrap(target);
                addMove(step1, "Addition (9)", "Add Target", {cur}, true);
                addMove(target, "Disj. Syllogism (4)", "Contradiction Found", {step1, negCur}, true);
                if (found) goto finish;
            }
        }

        if (imp != std::string::npos) {
            std::string P = unwrap(cur.substr(0, imp)), Q = unwrap(cur.substr(imp + 2));
            addMove("~" + wrap(P) + "V" + wrap(Q), "Material Impl. (16)", "Def of ->", {cur}, true);
            addMove("~" + wrap(Q) + "->~" + wrap(P), "Transposition (15)", "Contrapositive", {cur}, false);
            addMove(wrap(P) + "->(" + wrap(P) + "^" + wrap(Q) + ")", "Absorption (6)", "Absorb", {cur}, false);

            size_t pAnd = findMainOp(P, "^");
            if (pAnd != std::string::npos) {
                std::string A = unwrap(P.substr(0, pAnd)), B = unwrap(P.substr(pAnd+1));
                addMove(wrap(A) + "->(" + wrap(B) + "->" + wrap(Q) + ")", "Exportation (18)", "Ungroup", {cur}, true);
            }
            size_t qImp = findMainOp(Q, "->");
            if (qImp != std::string::npos) {
                 std::string B = unwrap(Q.substr(0, qImp)), C = unwrap(Q.substr(qImp+2));
                 addMove("(" + wrap(P) + "^" + wrap(B) + ")->" + wrap(C), "Exportation (18)", "Group", {cur}, true);
            }
        }
        
        if (lor != std::string::npos) {
            std::string P = unwrap(cur.substr(0, lor)), Q = unwrap(cur.substr(lor + 1));
            addMove(wrap(Q) + "V" + wrap(P), "Commutation (11)", "Swap", {cur}, false);
            if (P.size() > 0 && P[0] == '~') addMove(wrap(unwrap(P.substr(1))) + "->" + wrap(Q), "Material Impl. (16)", "Def of ->", {cur}, true);
            
            size_t qAnd = findMainOp(Q, "^");
            if (qAnd != std::string::npos) {
                std::string A = unwrap(Q.substr(0, qAnd)), B = unwrap(Q.substr(qAnd+1));
                addMove("(" + wrap(P) + "V" + wrap(A) + ")^(" + wrap(P) + "V" + wrap(B) + ")", "Distribution (13)", "Distribute V", {cur}, true);
            }
            size_t pAnd = findMainOp(P, "^");
            if (pAnd != std::string::npos) {
                std::string A = unwrap(P.substr(0, pAnd)), B = unwrap(P.substr(pAnd+1));
                addMove("(" + wrap(A) + "V" + wrap(Q) + ")^(" + wrap(B) + "V" + wrap(Q) + ")", "Distribution (13)", "Distribute V", {cur}, true);
            }
        }

        if (land != std::string::npos) {
            std::string P = unwrap(cur.substr(0, land)), Q = unwrap(cur.substr(land + 1));
            addMove(P, "Simplification (7)", "Extract", {cur}, true);
            addMove(Q, "Simplification (7)", "Extract", {cur}, true);
            addMove(wrap(Q) + "^" + wrap(P), "Commutation (11)", "Swap", {cur}, false);
            
            size_t lImp = findMainOp(P, "->"), rImp = findMainOp(Q, "->");
            if (lImp != std::string::npos && rImp != std::string::npos) {
                std::string A1 = unwrap(P.substr(0, lImp)), B1 = unwrap(P.substr(lImp+2));
                std::string A2 = unwrap(Q.substr(0, rImp)), B2 = unwrap(Q.substr(rImp+2));
                if (A1 == B2 && B1 == A2) addMove(wrap(A1) + "<->" + wrap(B1), "Equivalence (17)", "Construct <->", {cur}, true);
            }
        }

        if (leq != std::string::npos) {
            std::string P = unwrap(cur.substr(0, leq)), Q = unwrap(cur.substr(leq + 3));
            addMove("(" + wrap(P) + "->" + wrap(Q) + ")^(" + wrap(Q) + "->" + wrap(P) + ")", "Equivalence (17)", "Expand", {cur}, true);
        }

        if (cur.size() > 3 && cur[0] == '~' && cur[1] == '(' && cur.back() == ')') {
            std::string inner = cur.substr(2, cur.size() - 3);
            size_t inV = findMainOp(inner, "V"), inA = findMainOp(inner, "^");
            if (inV != std::string::npos) {
                std::string P = unwrap(inner.substr(0, inV)), Q = unwrap(inner.substr(inV + 1));
                addMove("~" + wrap(P) + "^~" + wrap(Q), "De Morgan (10)", "DM", {cur}, true);
            } else if (inA != std::string::npos) {
                std::string P = unwrap(inner.substr(0, inA)), Q = unwrap(inner.substr(inA + 1));
                addMove("~" + wrap(P) + "V~" + wrap(Q), "De Morgan (10)", "DM", {cur}, true);
            }
        }
        if (cur.size() >= 2 && cur[0] == '~' && cur[1] == '~') addMove(unwrap(cur.substr(2)), "Double Neg. (14)", "Remove ~~", {cur}, true);
        
        if (target != "???" && target.find("V") != std::string::npos) {
            size_t tV = findMainOp(target, "V");
            if (tV != std::string::npos) {
                std::string tL = unwrap(target.substr(0, tV)), tR = unwrap(target.substr(tV+1));
                if (cur == tL || cur == tR) addMove(target, "Addition (9)", "Match Target", {cur}, true);
            }
        }
        if (found) goto finish;

        for (const auto& other : seen) {
            if (other == cur) continue;
            std::string p1 = cur, p2 = other;
            for (int k = 0; k < 2; k++) {
                if (k == 1) std::swap(p1, p2);
                size_t arr = findMainOp(p1, "->");
                if (arr != std::string::npos) {
                    std::string P = unwrap(p1.substr(0, arr)), Q = unwrap(p1.substr(arr + 2));
                    if (P == p2) addMove(Q, "Modus Ponens (1)", "MP", {p1, p2}, true);
                    if (p2 == "~" + wrap(Q) || (Q.size()>0 && Q[0]=='~' && p2==unwrap(Q.substr(1)))) {
                        addMove("~" + wrap(P), "Modus Tollens (2)", "MT", {p1, p2}, true);
                    }
                    size_t arr2 = findMainOp(p2, "->");
                    if (arr2 != std::string::npos) {
                        std::string Q2 = unwrap(p2.substr(0, arr2)), R = unwrap(p2.substr(arr2 + 2));
                        if (Q == Q2) addMove(wrap(P) + "->" + wrap(R), "Hyp. Syllogism (3)", "HS", {p1, p2}, false);
                        if (P == Q2) { 
                            size_t subImp = findMainOp(Q, "->"); 
                            if (subImp != std::string::npos) {
                                std::string qA = unwrap(Q.substr(0, subImp)), qB = unwrap(Q.substr(subImp+2));
                                if (R == qA) addMove(wrap(P) + "->" + wrap(qB), "Imp. Dist.", "Distribute", {p1, p2}, true);
                            }
                        }
                    }
                    if (arr2 != std::string::npos) {
                        std::string A2 = unwrap(p2.substr(0, arr2)), B2 = unwrap(p2.substr(arr2+2));
                        if (P == B2 && Q == A2) addMove(wrap(P) + "<->" + wrap(Q), "Equivalence (17)", "Merge", {p1, p2}, true);
                    }
                }
                size_t vel = findMainOp(p1, "V");
                if (vel != std::string::npos) {
                    std::string P = unwrap(p1.substr(0, vel)), Q = unwrap(p1.substr(vel + 1));
                    if (p2 == "~" + wrap(P) || (P.size()>0 && P[0]=='~' && p2==unwrap(P.substr(1)))) {
                        addMove(Q, "Disj. Syllogism (4)", "DS", {p1, p2}, true);
                    }
                    if (p2 == "~" + wrap(Q) || (Q.size()>0 && Q[0]=='~' && p2==unwrap(Q.substr(1)))) {
                        addMove(P, "Disj. Syllogism (4)", "DS", {p1, p2}, true);
                    }
                }
                size_t conj = findMainOp(p1, "^");
                if (conj != std::string::npos) {
                    std::string L = unwrap(p1.substr(0, conj)), R = unwrap(p1.substr(conj + 1));
                    size_t lArr = findMainOp(L, "->"), rArr = findMainOp(R, "->");
                    if (lArr != std::string::npos && rArr != std::string::npos) {
                        std::string p = unwrap(L.substr(0, lArr)), q = unwrap(L.substr(lArr + 2));
                        std::string r = unwrap(R.substr(0, rArr)), s = unwrap(R.substr(rArr + 2));
                        size_t vel2 = findMainOp(p2, "V");
                        if (vel2 != std::string::npos) {
                            std::string p2L = unwrap(p2.substr(0, vel2)), p2R = unwrap(p2.substr(vel2+1));
                            if ((p2L == p && p2R == r) || (p2L == r && p2R == p)) {
                                addMove(wrap(q) + "V" + wrap(s), "Constructive Dil. (5)", "CD", {p1, p2}, true);
                            }
                        }
                    }
                }
                if (p1.size() + p2.size() < 15) {
                    addMove(wrap(p1) + "^" + wrap(p2), "Conjunction (8)", "Join", {p1, p2}, false);
                }
                if (found) goto finish;
            }
        }
    }

finish:
    std::string html = "<div class='proof-container'><h3 style='color:#0072ff;'>LOGIC PROOF</h3>";
    html += "<table class='proof-table'><tr><th style='width:10%'>Step</th><th style='width:35%'>Statement</th><th style='width:25%'>Rule</th><th style='width:30%'>Reasoning</th></tr>";

    if (found) {
        std::vector<std::string> steps;
        std::vector<std::string> stack;
        std::set<std::string> visited;
        stack.push_back(target);

        while (!stack.empty()) {
            std::string curr = stack.back(); stack.pop_back();
            if (visited.count(curr)) continue;
            visited.insert(curr); steps.push_back(curr);
            for (const auto& p : history[curr].parents) stack.push_back(p);
        }
        std::reverse(steps.begin(), steps.end());

        std::map<std::string, int> idMap;
        int stepCount = 1;
        for (const auto& s : steps) {
            std::string ruleStr = history[s].rule;
            if (!history[s].parents.empty()) {
                ruleStr += " <span style='color:#666; font-size:0.85em;'>(";
                for(size_t i=0; i<history[s].parents.size(); i++) {
                    if(i>0) ruleStr += ", ";
                    ruleStr += std::to_string(idMap[history[s].parents[i]]);
                }
                ruleStr += ")</span>";
            }
            html += "<tr><td>" + std::to_string(stepCount) + "</td><td><b>" + s + "</b></td><td>" + ruleStr + "</td><td style='color:#444; font-style:italic; font-size:0.9em;'>" + history[s].explanation + "</td></tr>";
            idMap[s] = stepCount++;
        }
        html += "</table><div style='color:#00c6ff; margin-top:15px; font-weight:bold; font-size:1.1em; border-top:1px solid #ddd; padding-top:10px;'>✓ PROVEN: " + target + "</div>";
    } else {
        html += "</table><div style='color:#ff4444; margin-top:10px; font-weight:bold;'>⚠ Target not reached.</div>";
        html += "<div style='color:#666; font-size:0.9em; margin-top:5px;'>Tip: Try checking for typos in the input.</div>";
    }
    html += "</div>";
    return html;
}

std::string ProofSolver::solve(std::string input) {
    std::stringstream ss(input); std::string line, out;
    while (std::getline(ss, line)) { if (!clean(line).empty()) out += solveSingleProblem(line); }
    return out.empty() ? "No input" : out;
}