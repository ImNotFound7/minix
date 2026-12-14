"""Writes a deterministic order stream for the release gate.

    python3 gen_orders.py [--seed 816] [--count 400] > orders.csv

Prices sit around 100 with sub-tick decimals (e.g. 100.005), so a change in tick
rounding or in matching changes the resulting trades and the gate catches it.
About 10% of rows cancel an earlier order.
"""
import argparse
import csv
import random
import sys


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed", type=int, default=816)
    ap.add_argument("--count", type=int, default=400)
    args = ap.parse_args()

    rng = random.Random(args.seed)
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(["op", "client_order_id", "side", "price", "qty"])
    placed = []
    for i in range(1, args.count + 1):
        if placed and rng.random() < 0.1:
            out.writerow(["CANCEL", rng.choice(placed), "", "", ""])
            continue
        cid = f"r{i}"
        side = rng.choice(["BUY", "SELL"])
        price = round(100 + rng.uniform(-0.5, 0.5), 3)
        qty = rng.randint(1, 100)
        out.writerow(["NEW", cid, side, f"{price:.3f}", qty])
        placed.append(cid)


if __name__ == "__main__":
    main()
