import sys
import re

def interpret_llvm(ll_file_path):
    with open(ll_file_path, 'r') as f:
        lines = f.readlines()

    strings = {}
    
    # 1. Parse string constants
    for line in lines:
        match = re.match(r'@\.str(\d+)\s*=\s*.*constant\s+\[\d+\s*x\s*i8\]\s*c"([^"]+)"', line)
        if match:
            idx = int(match.group(1))
            val = match.group(2)
            # Unescape LLVM hex sequences like \0A, \09, \22, \5C, \00
            val = val.replace('\\0A', '\n').replace('\\09', '\t').replace('\\22', '"').replace('\\5C', '\\').replace('\\00', '')
            strings[idx] = val

    # 2. Execute main instructions
    in_main = False
    for line in lines:
        line = line.strip()
        if line.startswith('define i32 @main()'):
            in_main = True
            continue
        if in_main and line.startswith('}'):
            in_main = False
            break

        if in_main:
            # Parse putchar
            putchar_match = re.search(r'call i32 @putchar\(i32 (\d+)\)', line)
            if putchar_match:
                char_code = int(putchar_match.group(1))
                sys.stdout.write(chr(char_code))
                continue

            # Parse printf
            printf_match = re.search(r'call i32 @printf\(ptr @\.str(\d+),\s*i32\s*(-?\d+)\)', line)
            if printf_match:
                str_idx = int(printf_match.group(1))
                val = int(printf_match.group(2))
                fmt_str = strings.get(str_idx, '')
                # Replace %d with the value
                output = fmt_str.replace('%d', str(val))
                sys.stdout.write(output)
                continue

            # Parse return
            ret_match = re.search(r'ret i32 (\d+)', line)
            if ret_match:
                ret_val = int(ret_match.group(1))
                return ret_val
    return 0

if __name__ == '__main__':
    if len(sys.argv) < 2:
        print("Usage: python run_llvm.py <file.ll>")
        sys.exit(1)
    
    exit_code = interpret_llvm(sys.argv[1])
    sys.exit(exit_code)
