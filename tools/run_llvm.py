"""
run_llvm.py – A simple interpreter for cppcomp's LLVM-like IR output.
Supports: basic arithmetic, comparisons, alloca/store/load, call/ret,
          br (conditional and unconditional), putchar, printf, and @.str globals.
"""
import sys
import re

# ── Parsing helpers ──────────────────────────────────────────────────────────

def parse_ir(lines):
    """
    Returns:
        strings: dict[int, str]           – parsed global string constants
        functions: dict[str, list[str]]   – function name -> list of IR lines
        params: dict[str, list[str]]      – function name -> list of param names
    """
    strings = {}
    functions = {}
    fn_params = {}

    current_fn = None
    fn_lines = []

    for line in lines:
        raw = line.rstrip()
        stripped = raw.strip()

        # Global string constant
        m = re.match(r'@\.str(\d+)\s*=.*constant\s+\[\d+\s*x\s*i8\]\s*c"([^"]*)"', stripped)
        if m:
            idx = int(m.group(1))
            val = m.group(2)
            val = val.replace('\\0A', '\n').replace('\\09', '\t')
            val = val.replace('\\22', '"').replace('\\5C', '\\').replace('\\00', '')
            strings[idx] = val
            continue

        # Function definition start
        m = re.match(r'define\s+\S+\s+@(\w+)\(([^)]*)\)', stripped)
        if m:
            current_fn = m.group(1)
            raw_params = m.group(2)
            pnames = []
            for p in raw_params.split(','):
                p = p.strip()
                parts = p.split()
                if len(parts) >= 2:
                    pnames.append(parts[-1].lstrip('%'))
            fn_params[current_fn] = pnames
            fn_lines = []
            continue

        # Function end
        if stripped == '}' and current_fn is not None:
            functions[current_fn] = fn_lines
            current_fn = None
            fn_lines = []
            continue

        # Inside function body
        if current_fn is not None and stripped:
            fn_lines.append(stripped)

    return strings, functions, fn_params


# ── Value resolution ─────────────────────────────────────────────────────────

def resolve(v, regs, strings):
    """Resolve a value token to a Python int or str."""
    v = v.strip()
    if v.startswith('%'):
        key = v.lstrip('%')
        return regs.get(key, 0)
    if v.startswith('@.str'):
        idx = int(re.match(r'@\.str(\d+)', v).group(1))
        return strings.get(idx, '')
    try:
        return int(v)
    except ValueError:
        return 0


# ── Function executor ─────────────────────────────────────────────────────────

def run_function(fn_name, args, functions, fn_params, strings, depth=0):
    if depth > 500:
        raise RecursionError(f"Stack overflow in {fn_name}")

    if fn_name == 'putchar':
        char_code = args[0] if args else 0
        sys.stdout.write(chr(char_code))
        sys.stdout.flush()
        return char_code

    if fn_name == 'printf':
        fmt = args[0] if args else ''
        rest = args[1:]
        output = fmt
        for val in rest:
            output = re.sub(r'%d', str(val), output, count=1)
        sys.stdout.write(output)
        sys.stdout.flush()
        return len(output)

    if fn_name not in functions:
        return 0

    body = functions[fn_name]
    pnames = fn_params.get(fn_name, [])

    regs = {}  # register name (without %) -> value
    memory = {}  # alloca slot name -> value

    # Bind parameters
    for i, pname in enumerate(pnames):
        regs[pname] = args[i] if i < len(args) else 0

    # Build label -> line index map
    label_map = {}
    for idx, line in enumerate(body):
        m = re.match(r'^(\w[\w\d.]*):$', line)
        if m:
            label_map[m.group(1)] = idx

    pc = 0
    while pc < len(body):
        line = body[pc]
        pc += 1

        # Skip label lines
        if re.match(r'^\w[\w\d.]*:$', line):
            continue

        # ret
        m = re.match(r'ret\s+\S+\s+(.+)', line)
        if m:
            return resolve(m.group(1), regs, strings)
        if line == 'ret void':
            return None

        # alloca
        m = re.match(r'%(\S+)\s*=\s*alloca\s+\S+', line)
        if m:
            slot = m.group(1)
            memory[slot] = 0
            regs[slot] = slot  # slot ref
            continue

        # store
        m = re.match(r'store\s+\S+\s+(.+?),\s*ptr\s+%(\S+)', line)
        if m:
            val = resolve(m.group(1), regs, strings)
            slot = m.group(2)
            memory[slot] = val
            continue

        # load
        m = re.match(r'%(\S+)\s*=\s*load\s+\S+,\s*ptr\s+%(\S+)', line)
        if m:
            dest = m.group(1)
            slot = m.group(2)
            regs[dest] = memory.get(slot, 0)
            continue

        # unconditional branch
        m = re.match(r'br\s+label\s+%(\S+)', line)
        if m:
            target = m.group(1)
            if target in label_map:
                pc = label_map[target] + 1
            continue

        # conditional branch
        m = re.match(r'br\s+i1\s+(%\S+),\s*label\s+%(\S+),\s*label\s+%(\S+)', line)
        if m:
            cond = resolve(m.group(1), regs, strings)
            true_lbl = m.group(2)
            false_lbl = m.group(3)
            target = true_lbl if cond else false_lbl
            if target in label_map:
                pc = label_map[target] + 1
            continue

        # binary ops
        m = re.match(r'%(\S+)\s*=\s*(add|sub|mul|sdiv|srem)\s+\S+\s+(.+?),\s*(.+)', line)
        if m:
            dest, op, lv, rv = m.group(1), m.group(2), m.group(3), m.group(4)
            l, r = resolve(lv, regs, strings), resolve(rv, regs, strings)
            if op == 'add':   regs[dest] = l + r
            elif op == 'sub': regs[dest] = l - r
            elif op == 'mul': regs[dest] = l * r
            elif op == 'sdiv': regs[dest] = int(l / r)
            elif op == 'srem': regs[dest] = l % r
            continue

        # comparisons
        m = re.match(r'%(\S+)\s*=\s*icmp\s+(eq|ne|slt|sle|sgt|sge)\s+\S+\s+(.+?),\s*(.+)', line)
        if m:
            dest, op, lv, rv = m.group(1), m.group(2), m.group(3), m.group(4)
            l, r = resolve(lv, regs, strings), resolve(rv, regs, strings)
            if op == 'eq':   regs[dest] = int(l == r)
            elif op == 'ne': regs[dest] = int(l != r)
            elif op == 'slt': regs[dest] = int(l < r)
            elif op == 'sle': regs[dest] = int(l <= r)
            elif op == 'sgt': regs[dest] = int(l > r)
            elif op == 'sge': regs[dest] = int(l >= r)
            continue

        # call with assignment
        m = re.match(r'%(\S+)\s*=\s*call\s+\S+\s+@(\w+)\(([^)]*)\)', line)
        if m:
            dest, callee, raw_args = m.group(1), m.group(2), m.group(3)
            call_args = []
            for arg in raw_args.split(','):
                arg = arg.strip()
                parts = arg.split()
                if parts:
                    call_args.append(resolve(parts[-1], regs, strings))
            result = run_function(callee, call_args, functions, fn_params, strings, depth + 1)
            regs[dest] = result if result is not None else 0
            continue

        # call void
        m = re.match(r'call\s+\S+\s+@(\w+)\(([^)]*)\)', line)
        if m:
            callee, raw_args = m.group(1), m.group(2)
            call_args = []
            for arg in raw_args.split(','):
                arg = arg.strip()
                parts = arg.split()
                if parts:
                    call_args.append(resolve(parts[-1], regs, strings))
            run_function(callee, call_args, functions, fn_params, strings, depth + 1)
            continue

    return 0


# ── Entry point ───────────────────────────────────────────────────────────────

def interpret_llvm(ll_file_path):
    with open(ll_file_path, 'r') as f:
        lines = f.readlines()

    strings, functions, fn_params = parse_ir(lines)

    if 'main' not in functions:
        print("Error: no @main function found in IR.", file=sys.stderr)
        return 1

    result = run_function('main', [], functions, fn_params, strings)
    return result if result is not None else 0


if __name__ == '__main__':
    if len(sys.argv) < 2:
        print("Usage: python run_llvm.py <file.ll>")
        sys.exit(1)

    exit_code = interpret_llvm(sys.argv[1])
    sys.exit(exit_code)
