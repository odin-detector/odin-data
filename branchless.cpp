#include <iostream>

int isGreater_branchless(int a, int b) {
    int mapping[3] = {-1, 0, 1};
    int result[3] = {0, (a!=b) + (a >= b)};
    return mapping[result[a >= b]];
}

int isGreater(int a, int b) {
    int res;
    if (a < b) res = -1;
    else if(a == b) res = 0;
    else res = 1;
    return res;
}

int main() {
    std::cout << "is 3 > 2: " << isGreater_branchless(3, 2) << '\n';
    std::cout << "is 2 > 3: " << isGreater_branchless(2, 3) << '\n';
    std::cout << "is 2 > 2: " << isGreater_branchless(2, 2) << '\n';
}
