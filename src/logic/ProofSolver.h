#ifndef PROOFSOLVER_H
#define PROOFSOLVER_H

#include <string>
#include <vector>

class ProofSolver {
public:
    // Static method: matches the .cpp implementation
    static std::string solve(std::string input);

private:
    static std::string normalize(std::string input);
    static std::string clean(std::string input);
    static std::string solveSingleProblem(std::string input);
};

#endif