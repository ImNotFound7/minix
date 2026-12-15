#!/usr/bin/env python3
"""Simulated traders for a MiniX symbol, so the book looks like a real market.

    ./scripts/market-sim.py                 # MINX through localhost:8080 (forward.sh)
    ./scripts/market-sim.py --symbol ABC --speed 2

Who trades, roughly as on a real exchange:
  * Fair value: the "true" price. A random walk with rare news jumps. Nobody
    sees it directly; prices follow it because informed traders act on it.
  * A market maker quotes 5 levels each side around fair value. It shades its
    quotes against its inventory (long -> quotes lower, to sell) and requotes
    only the levels that moved, so the book is never empty.
  * Takers arrive at random times and trade at once (orders that cross the
    spread, leftover cancelled). Informed ones trade toward fair value,
    momentum ones follow the last moves, the rest are noise. Sizes are mostly
    small with the occasional large order.
  * Patient traders rest limit orders a little away from the market and cancel
    them after 20-90 s.
Ctrl-C (or kill) cancels every order the simulator still has resting. Standard library only.
"""
import argparse
import json
import math
import random
import signal
import time
import urllib.error
import urllib.request
import uuid

TICK = 0.01


class Gateway:
    def __init__(self, base):
        self.base = base.rstrip("/") + "/api/v1"

    def call(self, method, path, body=None):
        data = json.dumps(body).encode() if body is not None else None
        req = urllib.request.Request(self.base + path, data=data, method=method,
                                     headers={"Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(req, timeout=5) as r:
                return r.status, json.loads(r.read() or b"{}")
        except urllib.error.HTTPError as e:
            return e.code, {}

    def place(self, symbol, kind, side, price, qty):
        status, o = self.call("POST", "/orders", {
            "clientOrderId": f"sim-{kind}-{uuid.uuid4().hex[:10]}",
            "symbol": symbol, "side": side, "price": round(price, 2), "qty": int(qty)})
        return o if status == 200 else None

    def cancel(self, order_id):
        return self.call("DELETE", f"/orders/{order_id}")[0] == 200


def ticks(p):
    return round(round(p / TICK) * TICK, 2)


def order_size():
    # Mostly 5-20 shares, now and then a few hundred (heavy tail, like real flow).
    return max(1, min(500, int(math.exp(random.gauss(2.3, 0.8)))))


class Sim:
    def __init__(self, gw, symbol, speed):
        self.gw, self.symbol, self.speed = gw, symbol, speed
        self.mm = {}          # price -> (orderId, side) of the market maker's quotes
        self.patient = []     # (expires_at, orderId)
        self.inventory = 0    # market maker's shares, from its fills in the trade list
        self.seen = set()
        self.recent = []      # last trade prices, for momentum traders
        self.fair = self.last_price() or 100.0

    def last_price(self):
        status, t = self.gw.call("GET", f"/trades?symbol={self.symbol}&limit=20")
        trades = t.get("trades", []) if status == 200 else []
        return float(trades[-1]["price"]) if trades else None

    def book(self):
        status, b = self.gw.call("GET", f"/book/{self.symbol}?depth=1")
        if status != 200:
            raise ConnectionError(f"book returned {status}")
        bid = float(b["bids"][0]["price"]) if b["bids"] else None
        ask = float(b["asks"][0]["price"]) if b["asks"] else None
        return bid, ask

    def read_trades(self):
        status, t = self.gw.call("GET", f"/trades?symbol={self.symbol}&limit=50")
        for tr in t.get("trades", []) if status == 200 else []:
            key = (tr["tradeId"], tr["buyClientOrderId"], tr["sellClientOrderId"])
            if key in self.seen:
                continue
            self.seen.add(key)
            self.recent = (self.recent + [float(tr["price"])])[-10:]
            if tr["buyClientOrderId"].startswith("sim-mm-"):
                self.inventory += tr["qty"]
            if tr["sellClientOrderId"].startswith("sim-mm-"):
                self.inventory -= tr["qty"]

    def move_fair_value(self, dt):
        # ~0.04% per sqrt(second) of noise: a few tenths of a rupee per minute at 100.
        self.fair *= math.exp(0.0004 * math.sqrt(dt) * random.gauss(0, 1))
        if random.random() < dt / 90:  # news roughly every 90 s
            jump = random.choice([-1, 1]) * random.uniform(0.003, 0.008)
            self.fair *= 1 + jump
            print(f"{time.strftime('%H:%M:%S')}  news: fair value {jump:+.1%} -> {self.fair:.2f}")

    def requote(self):
        # Quotes centred on fair value, shifted against inventory, wider when it is large.
        skew = -self.inventory * 0.0015
        half = max(0.02, 0.0003 * self.fair) * (1 + abs(self.inventory) / 400)
        want = {}
        for i in range(5):
            gap = half + i * 0.04
            want[ticks(self.fair + skew - gap)] = "BUY"
            want[ticks(self.fair + skew + gap)] = "SELL"
        for price, (oid, side) in list(self.mm.items()):
            if want.get(price) != side:
                self.gw.cancel(oid)          # 404 just means it already filled
                del self.mm[price]
        for i, (price, side) in enumerate(sorted(want.items(), key=lambda x: abs(x[0] - self.fair))):
            if price not in self.mm:
                level = i // 2
                qty = int(random.uniform(15, 35) * 1.4 ** level)
                o = self.gw.place(self.symbol, "mm", side, price, qty)
                if o and o["status"] != "FILLED":
                    self.mm[price] = (o["orderId"], side)

    def taker(self, bid, ask):
        mid = (bid + ask) / 2 if bid and ask else self.fair
        kind = random.choices(["informed", "momentum", "noise"], [0.3, 0.2, 0.5])[0]
        if kind == "informed" and abs(self.fair - mid) > 0.02:
            side = "BUY" if self.fair > mid else "SELL"
        elif kind == "momentum" and len(self.recent) >= 4 and self.recent[-1] != self.recent[-4]:
            side = "BUY" if self.recent[-1] > self.recent[-4] else "SELL"
        else:
            kind, side = "noise", random.choice(["BUY", "SELL"])
        slip = random.choice([0, 0, 0.01, 0.03])  # willing to walk a level or two
        price = (ask or self.fair + 0.05) + slip if side == "BUY" else (bid or self.fair - 0.05) - slip
        qty = order_size()
        o = self.gw.place(self.symbol, "tk", side, price, qty)
        if not o:
            return
        if o["remaining"]:
            self.gw.cancel(o["orderId"])      # immediate-or-cancel: never rests
        done = o["qty"] - o["remaining"]
        if done:
            avg = sum(f["price"] * f["qty"] for f in o["fills"]) / done
            print(f"{time.strftime('%H:%M:%S')}  {kind:8} {side.lower():4} {done:4} at {avg:7.2f}"
                  f"   fair {self.fair:7.2f}  maker holds {self.inventory:+d}")

    def patient_order(self):
        side = random.choice(["BUY", "SELL"])
        away = random.uniform(0.05, 0.40)
        price = ticks(self.fair - away if side == "BUY" else self.fair + away)
        o = self.gw.place(self.symbol, "lp", side, price, order_size())
        if o and o["status"] != "FILLED":
            self.patient.append((time.time() + random.uniform(20, 90), o["orderId"]))

    def expire_patient(self):
        now = time.time()
        for exp, oid in [p for p in self.patient if p[0] <= now]:
            self.gw.cancel(oid)
        self.patient = [p for p in self.patient if p[0] > now]

    def cancel_all(self):
        for oid, _ in self.mm.values():
            self.gw.cancel(oid)
        for _, oid in self.patient:
            self.gw.cancel(oid)
        print(f"cancelled {len(self.mm) + len(self.patient)} resting simulator orders")

    def run(self):
        print(f"Simulating {self.symbol} from {self.fair:.2f}. Ctrl-C to stop.")
        step = 0.5
        last_quote = 0
        while True:
            try:
                self.move_fair_value(step)
                self.read_trades()
                if time.time() - last_quote > 2 / self.speed:
                    self.requote()
                    last_quote = time.time()
                bid, ask = self.book()
                if random.random() < 0.6 * self.speed * step:   # ~0.6 takers per second
                    self.taker(bid, ask)
                if random.random() < 0.25 * self.speed * step:  # ~0.25 patient orders per second
                    self.patient_order()
                self.expire_patient()
            except (OSError, ConnectionError, KeyError, ValueError) as e:
                print(f"{time.strftime('%H:%M:%S')}  gateway not answering ({e}), retrying")
                time.sleep(2)
            time.sleep(step)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--symbol", default="MINX")
    ap.add_argument("--gateway", default="http://localhost:8080")
    ap.add_argument("--speed", type=float, default=1.0, help="activity multiplier (default 1)")
    args = ap.parse_args()
    sim = Sim(Gateway(args.gateway), args.symbol.upper(), args.speed)

    def stop(*_):
        raise KeyboardInterrupt

    signal.signal(signal.SIGTERM, stop)
    try:
        sim.run()
    except KeyboardInterrupt:
        sim.cancel_all()
