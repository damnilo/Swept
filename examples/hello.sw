
let a = 'a';
let b = 5 + 5 * 3;

let c = 5;

print(a);
print(b);

if b < c {
	print(c);
} else {
	print(b);
}

for i in 0..b {
	c = c + i;
}

print(c);

func add(x: int, y:int): int {
	return x + y;
}

let t = add(c, b);
print(t);
