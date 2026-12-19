#include <iostream>

constexpr char message[] = {
#embed "message.txt"
    , 0
};

int main() {
    std::cout << message;
}
