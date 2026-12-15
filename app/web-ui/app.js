// MiniX web UI: talks only to the gateway (/api/v1, proxied by nginx). Refreshes every 2 s.
const $ = (id) => document.getElementById(id);
const fmtPrice = (p) => Number(p).toFixed(2);
const fmtQty = (q) => Number(q).toLocaleString("en-US");
const fmtMoney = (v) => Number(v).toLocaleString("en-US", { minimumFractionDigits: 2, maximumFractionDigits: 2 });

let symbol = "MINX";
let seenTrades = new Set();
let firstLoad = true;
const myOrders = []; // orders placed from this page, newest first
const myFills = new Map(); // fills of my orders, keyed per trade and side
let lastPrice = null;
let priceTouched = false; // until the user sets a price, the ticket follows the last trade

function el(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

async function api(path, options) {
  const res = await fetch("/api/v1" + path, options);
  const body = await res.json().catch(() => ({}));
  if (!res.ok) {
    const err = new Error(body.error || res.status + " " + res.statusText);
    err.status = res.status;
    throw err;
  }
  return body;
}

// ---------- order ticket ----------
const side = () => document.querySelector('input[name="side"]:checked').value;

function updateTicket() {
  const price = Number($("price").value);
  const qty = Number($("qty").value);
  const valid = price > 0 && Number.isInteger(qty) && qty > 0;
  $("order-value").textContent = valid ? fmtMoney(price * qty) : "–";
  const verb = side() === "BUY" ? "Buy" : "Sell";
  $("submit").textContent = valid ? `${verb} ${fmtQty(qty)} ${symbol} at ${fmtPrice(price)}` : `${verb} ${symbol}`;
  $("submit").className = "submit " + side().toLowerCase();
}

function setTicket(newSide, price) {
  priceTouched = true;
  document.querySelector(`input[name="side"][value="${newSide}"]`).checked = true;
  $("price").value = fmtPrice(price);
  updateTicket();
  $("qty").focus();
}

function showResult(text, ok) {
  $("result").textContent = text;
  $("result").className = "result " + (ok ? "ok" : "bad");
}

$("order-form").addEventListener("input", (e) => { if (e.target.id === "price") priceTouched = true; updateTicket(); });

$("order-form").addEventListener("submit", async (event) => {
  event.preventDefault();
  const price = Number($("price").value);
  const qty = Number($("qty").value);
  if (!(price > 0)) return showResult("Enter a limit price above 0.", false);
  if (!Number.isInteger(qty) || qty < 1) return showResult("Enter a whole number of shares, at least 1.", false);

  $("submit").disabled = true;
  try {
    const o = await api("/orders", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        clientOrderId: "web-" + crypto.randomUUID().slice(0, 8),
        symbol, side: side(), price, qty,
      }),
    });
    const filled = o.qty - o.remaining;
    myOrders.unshift({ orderId: o.orderId, clientOrderId: o.clientOrderId, side: o.side, price: o.price, qty: o.qty, remaining: o.qty, status: "OPEN", symbol: o.symbol });
    o.fills.forEach(recordFill);
    const verb = o.side === "BUY" ? "Bought" : "Sold";
    if (o.status === "FILLED") showResult(`${verb} ${fmtQty(o.qty)} ${o.symbol} at up to ${fmtPrice(o.price)}.`, true);
    else if (filled > 0) showResult(`${verb} ${fmtQty(filled)} now; ${fmtQty(o.remaining)} wait in the book at ${fmtPrice(o.price)}.`, true);
    else showResult(`Order ${o.orderId} is in the book at ${fmtPrice(o.price)}, waiting for a match.`, true);
    renderMyOrders();
    renderPnl();
  } catch (e) {
    showResult("Order rejected: " + e.message, false);
  } finally {
    $("submit").disabled = false;
  }
  refresh();
});

// ---------- your orders and profit ----------
// A trade is mine when its buy or sell client order id is one this page sent.
// Fills come from the order response and from the trade list, so orders that
// rest in the book and fill later are counted too.
// ponytail: memory only, so a page reload forgets them; add a trader id on the server to keep them.
function recordFill(t) {
  let changed = false;
  for (const [side, id] of [["BUY", t.buyClientOrderId], ["SELL", t.sellClientOrderId]]) {
    const o = myOrders.find((m) => m.clientOrderId === id);
    const key = `${t.tradeId}|${t.buyClientOrderId}|${t.sellClientOrderId}|${side}`;
    if (!o || myFills.has(key)) continue;
    myFills.set(key, { symbol: t.symbol, side, price: Number(t.price), qty: t.qty });
    if (o.status === "OPEN") {
      o.remaining = Math.max(0, o.remaining - t.qty);
      if (o.remaining === 0) o.status = "FILLED";
    }
    changed = true;
  }
  return changed;
}

function renderPnl() {
  let boughtQty = 0, boughtValue = 0, soldQty = 0, soldValue = 0;
  for (const f of myFills.values()) {
    if (f.symbol !== symbol) continue;
    if (f.side === "BUY") { boughtQty += f.qty; boughtValue += f.qty * f.price; }
    else { soldQty += f.qty; soldValue += f.qty * f.price; }
  }
  const position = boughtQty - soldQty;
  const avg = (value, qty) => (qty ? ` at ${fmtPrice(value / qty)} avg` : "");
  $("pnl-bought").textContent = `${fmtQty(boughtQty)}${avg(boughtValue, boughtQty)}`;
  $("pnl-sold").textContent = `${fmtQty(soldQty)}${avg(soldValue, soldQty)}`;
  $("pnl-position").textContent = (position > 0 ? "+" : "") + fmtQty(position) + " shares";
  $("pnl-cash").textContent = fmtMoney(soldValue - boughtValue);

  const pnl = $("pnl-total");
  if (!myFills.size || (position !== 0 && lastPrice === null)) {
    pnl.textContent = "–";
    pnl.className = "";
    return;
  }
  // Total profit = cash from sales - cash paid for buys + shares still held at the last price.
  const total = soldValue - boughtValue + position * (lastPrice ?? 0);
  const rounded = Math.round(total * 100) / 100;
  pnl.textContent = (rounded > 0 ? "+" : "") + fmtMoney(rounded);
  pnl.className = rounded > 0 ? "bid-ink" : rounded < 0 ? "ask-ink" : "";
}

function orderState(o) {
  if (o.status === "FILLED") return "Filled";
  if (o.status === "CANCELLED") return o.note || "Cancelled";
  if (o.status === "CLOSED") return "Filled or closed";
  return o.remaining < o.qty ? `${fmtQty(o.remaining)} of ${fmtQty(o.qty)} still open` : "Open, waiting for a match";
}

function renderMyOrders() {
  const list = $("my-orders");
  if (!myOrders.length) {
    list.replaceChildren(el("li", "empty", "Orders you place here are listed so you can cancel them."));
    return;
  }
  list.replaceChildren(...myOrders.map((o) => {
    const li = el("li");
    const what = el("span", "what");
    what.append(el("span", o.side === "BUY" ? "side-buy" : "side-sell", o.side === "BUY" ? "Buy" : "Sell"),
      ` ${fmtQty(o.qty)} ${o.symbol} at ${fmtPrice(o.price)}`, el("span", "state", orderState(o)));
    li.append(what);
    if (o.status === "OPEN") {
      const btn = el("button", "cancel", "Cancel");
      btn.type = "button";
      btn.setAttribute("aria-label", `Cancel order ${o.orderId}`);
      btn.addEventListener("click", () => cancelOrder(o, btn));
      li.append(btn);
    }
    return li;
  }));
}

async function cancelOrder(o, btn) {
  btn.disabled = true;
  try {
    const r = await api("/orders/" + o.orderId, { method: "DELETE" });
    const filledBefore = o.qty - r.cancelledQty;
    o.status = "CANCELLED";
    o.note = filledBefore > 0 ? `Cancelled after ${fmtQty(filledBefore)} filled` : "Cancelled";
    showResult(`Order ${o.orderId} cancelled.`, true);
  } catch (e) {
    if (e.status === 404) {
      o.status = "CLOSED";
      showResult(`Order ${o.orderId} has nothing left to cancel; it was already filled.`, true);
    } else {
      showResult(`Could not cancel order ${o.orderId}: ${e.message}`, false);
      btn.disabled = false;
      return;
    }
  }
  renderMyOrders();
  refresh();
}

// ---------- market data ----------
function renderBook(book) {
  const depth = Math.max(1, ...book.bids.map((l) => l.qty), ...book.asks.map((l) => l.qty));
  const level = (l, kind) => {
    const b = el("button", "level");
    b.type = "button";
    b.style.setProperty("--d", (l.qty / depth).toFixed(3));
    b.append(el("span", "p", fmtPrice(l.price)), el("span", "q", fmtQty(l.qty)), el("span", "n", l.orders));
    // Clicking an ask prepares a buy at that price; clicking a bid prepares a sell.
    const action = kind === "ask" ? "BUY" : "SELL";
    b.setAttribute("aria-label", `${kind === "ask" ? "Ask" : "Bid"} ${fmtPrice(l.price)}, ${fmtQty(l.qty)} shares. Use for a ${action.toLowerCase()} order.`);
    b.addEventListener("click", () => setTicket(action, l.price));
    return b;
  };
  const fill = (node, levels, kind, emptyText) =>
    node.replaceChildren(...(levels.length ? levels.map((l) => level(l, kind)) : [el("div", "none", emptyText)]));
  fill($("asks"), book.asks.slice().reverse(), "ask", "No one is selling yet.");
  fill($("bids"), book.bids, "bid", "No one is buying yet.");

  const bestBid = book.bids[0], bestAsk = book.asks[0];
  $("stat-bid").textContent = bestBid ? fmtPrice(bestBid.price) : "–";
  $("stat-ask").textContent = bestAsk ? fmtPrice(bestAsk.price) : "–";
  $("stat-spread").textContent = bestBid && bestAsk ? fmtPrice(bestAsk.price - bestBid.price) : "–";
}

function renderTrades(trades) {
  // trades arrive oldest first; a tick is up or down compared with the trade before it
  const ticks = trades.map((t, i) => {
    const prev = trades[i - 1];
    const dir = !prev || t.price === prev.price ? "" : t.price > prev.price ? "up" : "down";
    return { t, dir, key: `${t.tradeId}|${t.executedAt}` };
  });
  $("trades").replaceChildren(...ticks.slice().reverse().map(({ t, dir, key }) => {
    const tr = el("tr", !firstLoad && !seenTrades.has(key) ? "new" : "");
    tr.append(el("td", "", t.executedAt.slice(11, 19)),
      el("td", dir, (dir === "up" ? "▲ " : dir === "down" ? "▼ " : "") + fmtPrice(t.price)),
      el("td", "", fmtQty(t.qty)));
    return tr;
  }));
  seenTrades = new Set(ticks.map((x) => x.key));
  if (trades.map(recordFill).some(Boolean)) renderMyOrders();
  $("trades-empty").hidden = trades.length > 0;

  const last = ticks[ticks.length - 1];
  lastPrice = last ? Number(last.t.price) : null;
  renderPnl();
  const volume = trades.reduce((sum, t) => sum + t.qty, 0);
  $("stat-volume").textContent = trades.length ? fmtQty(volume) : "–";
  $("stat-last").textContent = last ? fmtPrice(last.t.price) : "–";
  $("stat-last").className = last ? (last.dir === "up" ? "bid-ink" : last.dir === "down" ? "ask-ink" : "") : "";
  $("mid-last").textContent = last ? fmtPrice(last.t.price) : "–";
  if (last && !priceTouched) { $("price").value = fmtPrice(last.t.price); updateTicket(); }
  $("mid-last").className = "mid-last " + (last ? last.dir : "");
  $("mid-note").textContent = last
    ? `Last trade, ${fmtQty(last.t.qty)} shares at ${last.t.executedAt.slice(11, 19)} UTC`
    : "No trades yet";
}

async function refresh() {
  try {
    const [book, trades] = await Promise.all([
      api("/book/" + encodeURIComponent(symbol) + "?depth=10"),
      api("/trades?symbol=" + encodeURIComponent(symbol) + "&limit=50"),
    ]);
    renderBook(book);
    renderTrades(trades.trades);
    firstLoad = false;
    $("status").textContent = "Live";
    $("status").className = "status ok";
  } catch (e) {
    $("status").textContent = "Can't reach the exchange, retrying";
    $("status").title = e.message;
    $("status").className = "status bad";
  }
}

function switchSymbol() {
  const next = $("symbol").value.trim().toUpperCase();
  if (!/^[A-Z0-9-]{1,32}$/.test(next)) {
    $("symbol").value = symbol;
    return showResult("A symbol uses letters, digits and dashes only.", false);
  }
  $("symbol").value = next;
  if (next === symbol) return;
  symbol = next;
  priceTouched = false;
  seenTrades = new Set();
  firstLoad = true;
  lastPrice = null;
  updateTicket();
  renderPnl();
  refresh();
}
$("symbol").addEventListener("change", switchSymbol);
$("symbol").addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); switchSymbol(); } });

// version.txt is written at image build time (Jenkins passes the image tag).
fetch("version.txt")
  .then((r) => (r.ok ? r.text() : "dev"))
  .then((v) => ($("version").textContent = v.trim()));

updateTicket();
refresh();
setInterval(refresh, 2000);
