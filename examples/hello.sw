func add(x: int, y: int): int {
    return x + y;
}

func greet(who: string): string {
    return "hi " + who;
}

func outer(x: int): int {
    func inner(y: int): int {
	    return y + 1;
    }

    return inner(x);
}

func mul_list(x: float, xs: Tensor[3]): Tensor[3] {

    foreach i in xs {
        i = i * x;
    }

    return xs;
}

func mul_matrix(x: float, xs: Tensor[3, 3]): Tensor[3, 3] {
    foreach i in xs {
        foreach j in i {
            j = j * x;
        }
    }

    return xs;
}

let a = 'a';
let b = 5 + 5 * 3;
let c = 5;
const scale = 2.5;
let ok = true;
let missing = null;

print(a);
print(b);
print(c);
print(scale);
print(ok);
print(!ok);
print(missing);
print(-b);
print(b - c);
print(b / c);
print(b % 7);
print(scale * 2.0);
print(scale % 2.0);
print(ok && false);
print(ok || false);
print(b == 20);

if b < c {
    print(c);
} else {
    print(b);
}

let bigger = if b > c { b } else { c };
print(bigger);

let n = 0;
while n < 3 {
    n = n + 1;
}
print(n);

let sum = 0;
for i in 0..4 {
    sum = sum + i;
}
print(sum);

print(add(c, b));
print(add(y = 3, x = 1));
print(outer(4));
print(greet("Ada"));

let word = "voice";
print("hello" + " " + word);
print(f"n={b} ok={ok} ch={a} word={word} scale={scale}");

let list = [1, 2, 3];
let matrix = [[1, 2, 3], [2, 4, 6], [7, 8, 9]];

print(list);
print(matrix);

print(mul_list(20.0, list));
print(mul_matrix(20.0, matrix));
