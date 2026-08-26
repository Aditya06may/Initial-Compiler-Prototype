int putchar(int c);
int printf(const char* format, int val);

int main() {
    putchar(72);  // 'H'
    putchar(101); // 'e'
    putchar(108); // 'l'
    putchar(108); // 'l'
    putchar(111); // 'o'
    putchar(10);  // '\n'

    printf("Value is: %d\n", 42);
    return 0;
}
