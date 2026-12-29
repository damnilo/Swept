shape B;

func layer(x: Tensor[B, 3], w: Tensor[3, 2], b: Tensor[2]): Tensor[B, 2] {
    return x @ w + b;
}

func twice(x: Tensor[B, 3], w: Tensor[3, 2], b: Tensor[2]): Tensor[B, 2] {
    return layer(x, w, b);
}

func take(x: Tensor[2, 2]): Tensor[2, 2] {
    return x;
}

let x = [[1, 2, 3], [4, 5, 6]];
let one = [[1, 2, 3]];
let w = [[1, 0], [0, 1], [1, 1]];
let b = [10, 20];

print(layer(x, w, b));
print(layer(one, w, b));
print(take(twice(x, w, b)));
print(layer(x = x, w = w, b = b));
