float powInt(float x, uint n) {
    float result = 1.0;
    float base = x;

    while (n > 0u) {
        if ((n & 1u) != 0u)
            result *= base;

        base *= base;
        n >>= 1u;
    }

    return result;
}
