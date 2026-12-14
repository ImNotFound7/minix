-- Orders and trades as returned by the engine (see docs/interfaces.md).
-- seq columns hold the engine's orderId / tradeId. The engine restarts them from 1 on every
-- release, so they are indexed but deliberately NOT unique.

CREATE TABLE orders (
    id              BIGSERIAL     PRIMARY KEY,
    client_order_id VARCHAR(64)   NOT NULL,
    symbol          VARCHAR(32)   NOT NULL,
    side            VARCHAR(4)    NOT NULL CHECK (side IN ('BUY', 'SELL')),
    price           NUMERIC(18,4) NOT NULL CHECK (price > 0),
    qty             BIGINT        NOT NULL CHECK (qty > 0),
    remaining       BIGINT        NOT NULL CHECK (remaining >= 0),
    seq             BIGINT        NOT NULL,
    status          VARCHAR(10)   NOT NULL CHECK (status IN ('OPEN', 'FILLED', 'CANCELLED')),
    created_at      TIMESTAMPTZ   NOT NULL
);

CREATE INDEX orders_seq_idx ON orders (seq);

CREATE TABLE trades (
    id                   BIGSERIAL     PRIMARY KEY,
    symbol               VARCHAR(32)   NOT NULL,
    buy_order_id         BIGINT        NOT NULL,
    sell_order_id        BIGINT        NOT NULL,
    buy_client_order_id  VARCHAR(64)   NOT NULL,
    sell_client_order_id VARCHAR(64)   NOT NULL,
    price                NUMERIC(18,4) NOT NULL CHECK (price > 0),
    qty                  BIGINT        NOT NULL CHECK (qty > 0),
    seq                  BIGINT        NOT NULL,
    executed_at          TIMESTAMPTZ   NOT NULL
);

CREATE INDEX trades_symbol_id_idx ON trades (symbol, id);
