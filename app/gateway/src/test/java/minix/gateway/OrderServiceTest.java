package minix.gateway;

import static org.assertj.core.api.Assertions.assertThat;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.when;

import java.math.BigDecimal;
import java.time.Clock;
import java.time.Instant;
import java.time.ZoneOffset;
import java.util.List;
import java.util.Optional;

import minix.gateway.api.OrderRequest;
import minix.gateway.domain.OrderEntity;
import minix.gateway.domain.OrderRepository;
import minix.gateway.domain.TradeEntity;
import minix.gateway.domain.TradeRepository;
import minix.gateway.engine.EngineClient;
import minix.gateway.engine.EngineDtos;
import minix.gateway.service.OrderService;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.mockito.ArgumentCaptor;
import org.springframework.data.domain.Limit;

class OrderServiceTest {

    private static final Instant NOW = Instant.parse("2026-12-14T10:00:00Z");

    private final EngineClient engine = mock(EngineClient.class);
    private final OrderRepository orders = mock(OrderRepository.class);
    private final TradeRepository trades = mock(TradeRepository.class);
    private OrderService service;

    @BeforeEach
    void setUp() {
        service = new OrderService(engine, orders, trades, Clock.fixed(NOW, ZoneOffset.UTC));
    }

    @Test
    void placeStoresOrderAndFillsAndUpdatesTheRestingOrder() {
        var fill = new EngineDtos.Trade(7, "MINX", 42, 17, "c-1001", "c-0990", new BigDecimal("101.20"), 60);
        when(engine.place(any())).thenReturn(new EngineDtos.Order(42, "c-1001", "MINX", "BUY",
                new BigDecimal("101.25"), 100, 40, "OPEN", List.of(fill)));
        var resting = new OrderEntity("c-0990", "MINX", "SELL", new BigDecimal("101.20"), 60, 60, 17, "OPEN", NOW);
        when(orders.findFirstBySeqAndStatusOrderByIdDesc(17, "OPEN")).thenReturn(Optional.of(resting));

        var result = service.place(new OrderRequest("c-1001", "MINX", "BUY", new BigDecimal("101.25"), 100L));

        assertThat(result.orderId()).isEqualTo(42);
        var savedOrder = ArgumentCaptor.forClass(OrderEntity.class);
        verify(orders).save(savedOrder.capture());
        assertThat(savedOrder.getValue().getSeq()).isEqualTo(42);
        assertThat(savedOrder.getValue().getRemaining()).isEqualTo(40);
        assertThat(savedOrder.getValue().getCreatedAt()).isEqualTo(NOW);

        var savedTrade = ArgumentCaptor.forClass(TradeEntity.class);
        verify(trades).save(savedTrade.capture());
        assertThat(savedTrade.getValue().getSeq()).isEqualTo(7);
        assertThat(savedTrade.getValue().getExecutedAt()).isEqualTo(NOW);

        assertThat(resting.getRemaining()).isZero();
        assertThat(resting.getStatus()).isEqualTo("FILLED");
    }

    @Test
    void cancelMarksTheOpenOrderCancelled() {
        when(engine.cancel(42)).thenReturn(new EngineDtos.Cancel(42, "CANCELLED", 40));
        var open = new OrderEntity("c-1001", "MINX", "BUY", new BigDecimal("101.25"), 100, 40, 42, "OPEN", NOW);
        when(orders.findFirstBySeqAndStatusOrderByIdDesc(42, "OPEN")).thenReturn(Optional.of(open));

        var result = service.cancel(42);

        assertThat(result.cancelledQty()).isEqualTo(40);
        assertThat(open.getStatus()).isEqualTo("CANCELLED");
    }

    @Test
    void tradesWithLimitReturnTheNewestOldestFirst() {
        var t1 = new TradeEntity("MINX", 2, 1, "b", "s", new BigDecimal("101.2500"), 5, 1, NOW);
        var t2 = new TradeEntity("MINX", 3, 1, "b", "s", new BigDecimal("101.3000"), 5, 2, NOW);
        when(trades.findBySymbolOrderByIdDesc("MINX", Limit.of(2))).thenReturn(List.of(t2, t1));

        var result = service.trades("MINX", 2);

        assertThat(result).extracting(OrderService.TradeView::tradeId).containsExactly(1L, 2L);
        assertThat(result.get(0).price()).isEqualByComparingTo("101.25");
        assertThat(result.get(0).price().toPlainString()).isEqualTo("101.25");
    }
}
