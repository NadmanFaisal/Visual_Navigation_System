#include <iostream>
#include "PrimeChecker.hpp"

// Comment added by nadman
int main(int argc, char **argv) {
    if (argc == 2) { // arguments must be 2
        int number = std::stoi(argv[1]);
        PrimeChecker pc;
        std::cout << "LastName, FirstName; " << number << " is a prime number? " << pc.isPrime(number) << std::endl; //name field reset
    }
    return 0;
}