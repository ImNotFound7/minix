package minix.gateway.service;

import java.math.BigDecimal;
import java.time.Clock;
import java.time.Instant;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

import minix.gateway.api.OrderRequest;
import minix.gateway.domain.OrderEntity;
import minix.gateway.domain.OrderRepository;
import minix.gateway.domain.TradeEntity;
import minix.gateway.domain.TradeRepository;
import minix.gateway.engine.EngineClient;
import minix.gateway.engine.EngineDtos;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.data.domain.Limit;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

@Service
public class OrderService {

    private static final Logger log = LoggerFactory.getLogger(OrderService.class);

    private final EngineClient engine;
    private final OrderRepository orders;
    private final TradeRepository trades;
    private final Clock clock;

    public OrderService(EngineClient engine, OrderRepository orders, TradeRepository trades, Clock clock) {
        this.engine = engine;
        this.orders = orders;
        this.trades = trades;
        this.clock = clock;
    }

    /** Sends the order to the engine, then stores it, its fills and the resting orders they hit. */
    // ponytail: engine call and DB write are not atomic; if the DB fails after the engine accepted,
    // the order exists only in the engine. Fine for a mock exchange, an outbox if it ever matters.
    @Transactional
    public EngineDtos.Order place(OrderRequest req) {
        EngineDtos.Order o = engine.place(new EngineDtos.PlaceOrder(
                req.clientOrderId(), req.symbol(), req.side(), req.price(), req.qty()));
        Instant now = clock.instant();

        orders.save(new OrderEntity(o.clientOrderId(), o.symbol(), o.side(), o.price(), o.qty(), o.remaining(),
                o.orderId(), o.status(), now));
        for (EngineDtos.Trade t : o.fills()) {
            trades.save(new TradeEntity(t.symbol(), t.buyOrderId(), t.sellOrderId(), t.buyClientOrderId(),
                    t.sellClientOrderId(), t.price(), t.qty(), t.tradeId(), now));
            long restingId = "BUY".equals(o.side()) ? t.sellOrderId() : t.buyOrderId();
            orders.findFirstBySeqAndStatusOrderByIdDesc(restingId, "OPEN").ifPresent(r -> r.fill(t.qty()));
            log.atInfo().setMessage("trade")
                    .addKeyValue("event", "trade").addKeyValue("trade_id", t.tradeId())
                    .addKeyValue("symbol", t.symbol()).addKeyValue("price", t.price()).addKeyValue("qty", t.qty())
                    .addKeyValue("buy_order_id", t.buyOrderId()).addKeyValue("sell_order_id", t.sellOrderId())
                    .log();
        }
        log.atInfo().setMessage("order accepted")
                .addKeyValue("event", "order_accepted").addKeyValue("order_id", o.orderId())
                .addKeyValue("client_order_id", o.clientOrderId()).addKeyValue("symbol", o.symbol())
                .addKeyValue("side", o.side()).addKeyValue("price", o.price()).addKeyValue("qty", o.qty())
                .addKeyValue("remaining", o.remaining()).addKeyValue("status", o.status())
                .addKeyValue("fills", o.fills().size())
                .log();
        return o;
    }

    @Transactional
    public EngineDtos.Cancel cancel(long orderId) {
        EngineDtos.Cancel c = engine.cancel(orderId);
        orders.findFirstBySeqAndStatusOrderByIdDesc(orderId, "OPEN").ifPresent(OrderEntity::cancel);
        log.atInfo().setMessage("order cancelled")
                .addKeyValue("event", "order_cancelled").addKeyValue("order_id", orderId)
                .addKeyValue("cancelled_qty", c.cancelledQty())
                .log();
        return c;
    }

    /** Trades from PostgreSQL, oldest first; with a limit, the newest `limit` of them. */
    @Transactional(readOnly = true)
    public List<TradeView> trades(String symbol, Integer limit) {
        List<TradeEntity> rows;
        if (limit == null) {
            rows = trades.findBySymbolOrderByIdAsc(symbol);
        } else {
            rows = new ArrayList<>(trades.findBySymbolOrderByIdDesc(symbol, Limit.of(limit)));
            Collections.reverse(rows);
        }
        return rows.stream().map(TradeView::of).toList();
    }

    public record TradeView(long tradeId, String symbol, long buyOrderId, long sellOrderId, String buyClientOrderId,
                            String sellClientOrderId, BigDecimal price, long qty, Instant executedAt) {
        static TradeView of(TradeEntity t) {
            return new TradeView(t.getSeq(), t.getSymbol(), t.getBuyOrderId(), t.getSellOrderId(),
                    t.getBuyClientOrderId(), t.getSellClientOrderId(), t.getPrice().stripTrailingZeros(),
                    t.getQty(), t.getExecutedAt());
        }
    }
}
