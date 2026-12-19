"""Generate the seamless 64×64 void-and-cluster rank tile for the panel test."""
from math import exp
from pathlib import Path
from random import Random

side = 64
size = side * side
marked = set(Random(847).sample(range(size), size // 10))
energy = [0] * size
kernel = [(dx, dy, round(1_000_000 * exp(-(dx*dx + dy*dy) / 4.5)))
          for dy in range(-7, 8) for dx in range(-7, 8)]


def update(i, delta):
    y, x = divmod(i, side)
    for dx, dy, weight in kernel:
        energy[(y + dy) % side * side + (x + dx) % side] += delta * weight


def remove():
    i = max(marked, key=energy.__getitem__)
    marked.remove(i)
    update(i, -1)
    return i


def insert():
    i = min((j for j in range(size) if j not in marked), key=energy.__getitem__)
    marked.add(i)
    update(i, 1)
    return i


for i in marked:
    update(i, 1)
while remove() != insert():
    pass
seed = marked.copy()
rank = [0] * size
for n in reversed(range(len(seed))):
    rank[remove()] = n
marked = seed.copy()
for i in marked:
    update(i, 1)
for n in range(len(seed), size):
    rank[insert()] = n
assert sorted(rank) == list(range(size))
out = Path(__file__).resolve().parents[1] / 'assets' / 'blue_noise.bin'
out.write_bytes(bytes(i * 256 // size for i in rank))
