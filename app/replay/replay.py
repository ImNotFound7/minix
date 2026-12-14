"""Release gate check: replays orders.csv against an engine and compares the trades.

    python3 replay.py --engine http://minix-engine-preview:8081            # verify, exit 1 on mismatch
    python3 replay.py --engine http://localhost:8081 --record              # rewrite expected_trades.csv

Each run uses its own symbol (VAL-<random>), so it never touches a real book and can run
against an engine that already has state. Trades are compared on who traded with whom, at what
price and quantity, in order; engine ids are ignored because they restart on every release.
Standard library only.
"""
import argparse
import csv
import json
import os
import sys
import time
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))


def call(method, url, body=None):
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(url, data=data, method=method, headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=5) as res:
            return res.status, json.load(res)
    except urllib.error.HTTPError as e:
        return e.code, json.load(e)


def wait_ready(engine, seconds=120):
    deadline = time.time() + seconds
    while time.time() < deadline:
        try:
            if call("GET", engine + "/health/ready")[0] == 200:
                return
        except OSError:
            pass
        time.sleep(2)
    sys.exit(f"engine at {engine} not ready after {seconds}s")


def replay(engine, orders_path, symbol):
    order_ids = {}
    trades = []
    with open(orders_path) as f:
        for row in csv.DictReader(f):
            if row["op"] == "CANCEL":
                oid = order_ids.get(row["client_order_id"])
                if oid is not None:
                    call("DELETE", f"{engine}/orders/{oid}")  # 404 if already filled: fine
                continue
            status, o = call("POST", engine + "/orders", {
                "clientOrderId": row["client_order_id"], "symbol": symbol, "side": row["side"],
                "price": float(row["price"]), "qty": int(row["qty"])})
            if status != 200:
                sys.exit(f"order {row['client_order_id']} rejected: {status} {o}")
            order_ids[row["client_order_id"]] = o["orderId"]
            for t in o["fills"]:
                trades.append([t["buyClientOrderId"], t["sellClientOrderId"], f"{t['price']:.4f}", str(t["qty"])])
    return trades


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", default=os.environ.get("ENGINE_URL", "http://minix-engine-preview:8081"))
    ap.add_argument("--orders", default=os.path.join(HERE, "orders.csv"))
    ap.add_argument("--expected", default=os.path.join(HERE, "expected_trades.csv"))
    ap.add_argument("--record", action="store_true", help="write the expected file instead of checking it")
    args = ap.parse_args()

    engine = args.engine.rstrip("/")
    wait_ready(engine)
    symbol = "VAL-" + os.urandom(4).hex().upper()
    trades = replay(engine, args.orders, symbol)
    header = ["buy_client_order_id", "sell_client_order_id", "price", "qty"]

    if args.record:
        with open(args.expected, "w", newline="") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(header)
            w.writerows(trades)
        print(f"recorded {len(trades)} trades to {args.expected}")
        return

    with open(args.expected) as f:
        expected = [row for row in csv.reader(f)][1:]
    if trades == expected:
        print(f"PASS: {len(trades)} trades on {symbol} match {os.path.basename(args.expected)}")
        return
    first = next((i for i, (a, b) in enumerate(zip(trades, expected)) if a != b), min(len(trades), len(expected)))
    print(f"FAIL: got {len(trades)} trades, expected {len(expected)}; first difference at trade {first + 1}")
    print(f"  got      {trades[first] if first < len(trades) else '(none)'}")
    print(f"  expected {expected[first] if first < len(expected) else '(none)'}")
    sys.exit(1)


if __name__ == "__main__":
    main()
