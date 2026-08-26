int putchar(int c);

int factorial(int n) {
    if (n <= 1) {
        return 1;
    }
    return n * factorial(n - 1);
}

int printInt(int n) {
    if (n < 0) {
        putchar(45); // '-'
        n = 0 - n;
    }
    if (n >= 10) {
        printInt(n / 10);
    }
    putchar(48 + n % 10); // '0' + digit
    return 0;
}

int printLine(int n) {
    printInt(n);
    putchar(10); // '\n'
    return 0;
}

int main() {
    // Print "Hello!" char by char
    putchar(72);  // H
    putchar(101); // e
    putchar(108); // l
    putchar(108); // l
    putchar(111); // o
    putchar(33);  // !
    putchar(10);  // \n

    // Print factorials 1..6
    int i = 1;
    while (i <= 6) {
        int result = factorial(i);
        printLine(result);
        i = i + 1;
    }

    return 0;
}
