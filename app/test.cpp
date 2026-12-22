#include "verify.hpp"
#include <iostream>
int main() { return aic::selftest(std::cout) ? 0 : 1; }
