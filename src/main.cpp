#include <iostream>
#include <string>
#include "logic/ProofSolver.h"

// CLI Mode: Reads text, solves it, prints result. 
// No server, no ports. Node.js handles the web part.
int main() {
    std::string input;
    while (std::getline(std::cin, input)) {
        if (input.empty()) continue;
        
        ProofSolver solver;
        std::cout << solver.solve(input) << std::endl;
    }
    return 0;
}