// MiniX web UI: talks only to the gateway (/api/v1, proxied by nginx). Refreshes every 2 s.
const $ = (id) => document.getElementById(id);
const symbol = () => $("symbol").value.trim().toUpperCase() || "MINX";

async function api(path, options) {
  const res = await fetch("/api/v1" + path, options);
  const body = await res.json().catch(() => ({}));
  if (!res.ok) throw new Error(body.error || res.status + " " + res.statusText);
  return body;
}

function rows(tbody, items, cells) {
  tbody.replaceChildren(...items.map((item) => {
    const tr = document.createElement("tr");
    for (const value of cells(item)) {
      const td = document.createElement("td");
      td.textContent = value;
      tr.append(td);
    }
    return tr;
  }));
}

const price = (p) => Number(p).toFixed(2);

async function refresh() {
  try {
    const [book, trades] = await Promise.all([
      api("/book/" + encodeURIComponent(symbol()) + "?depth=10"),
      api("/trades?symbol=" + encodeURIComponent(symbol()) + "&limit=20"),
    ]);
    rows($("bids"), book.bids, (l) => [price(l.price), l.qty, l.orders]);
    rows($("asks"), book.asks, (l) => [price(l.price), l.qty, l.orders]);
    rows($("trades"), trades.trades.slice().reverse(), (t) => [
      t.executedAt.slice(11, 19), t.tradeId, price(t.price), t.qty, t.buyOrderId, t.sellOrderId,
    ]);
    $("status").textContent = "live";
    $("status").className = "status ok";
  } catch (e) {
    $("status").textContent = "offline: " + e.message;
    $("status").className = "status bad";
  }
}

$("order-form").addEventListener("submit", async (event) => {
  event.preventDefault();
  const form = new FormData(event.target);
  const order = {
    clientOrderId: "web-" + crypto.randomUUID().slice(0, 8),
    symbol: symbol(),
    side: form.get("side"),
    price: Number(form.get("price")),
    qty: Number(form.get("qty")),
  };
  try {
    const o = await api("/orders", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(order),
    });
    const filled = o.fills.reduce((sum, f) => sum + f.qty, 0);
    $("result").textContent = `Order ${o.orderId}: ${o.side} ${o.qty} @ ${price(o.price)}, ${filled} filled, ${o.status}`;
    $("result").className = "result ok";
  } catch (e) {
    $("result").textContent = "Rejected: " + e.message;
    $("result").className = "result bad";
  }
  refresh();
});

$("symbol").addEventListener("change", refresh);

// version.txt is written at image build time (Jenkins passes the image tag).
fetch("version.txt")
  .then((r) => (r.ok ? r.text() : "dev"))
  .then((v) => ($("version").textContent = v.trim()));

refresh();
setInterval(refresh, 2000);
