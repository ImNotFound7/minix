package minix.gateway.domain;

import java.math.BigDecimal;
import java.time.Instant;

import jakarta.persistence.Column;
import jakarta.persistence.Entity;
import jakarta.persistence.GeneratedValue;
import jakarta.persistence.GenerationType;
import jakarta.persistence.Id;
import jakarta.persistence.Table;

@Entity
@Table(name = "trades")
public class TradeEntity {

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long id;

    @Column(nullable = false, length = 32)
    private String symbol;

    @Column(name = "buy_order_id", nullable = false)
    private long buyOrderId;

    @Column(name = "sell_order_id", nullable = false)
    private long sellOrderId;

    @Column(name = "buy_client_order_id", nullable = false, length = 64)
    private String buyClientOrderId;

    @Column(name = "sell_client_order_id", nullable = false, length = 64)
    private String sellClientOrderId;

    @Column(nullable = false, precision = 18, scale = 4)
    private BigDecimal price;

    @Column(nullable = false)
    private long qty;

    /** The engine's tradeId. Not unique: the engine restarts ids on every release. */
    @Column(nullable = false)
    private long seq;

    @Column(name = "executed_at", nullable = false)
    private Instant executedAt;

    protected TradeEntity() {
    }

    public TradeEntity(String symbol, long buyOrderId, long sellOrderId, String buyClientOrderId,
                       String sellClientOrderId, BigDecimal price, long qty, long seq, Instant executedAt) {
        this.symbol = symbol;
        this.buyOrderId = buyOrderId;
        this.sellOrderId = sellOrderId;
        this.buyClientOrderId = buyClientOrderId;
        this.sellClientOrderId = sellClientOrderId;
        this.price = price;
        this.qty = qty;
        this.seq = seq;
        this.executedAt = executedAt;
    }

    public Long getId() { return id; }
    public String getSymbol() { return symbol; }
    public long getBuyOrderId() { return buyOrderId; }
    public long getSellOrderId() { return sellOrderId; }
    public String getBuyClientOrderId() { return buyClientOrderId; }
    public String getSellClientOrderId() { return sellClientOrderId; }
    public BigDecimal getPrice() { return price; }
    public long getQty() { return qty; }
    public long getSeq() { return seq; }
    public Instant getExecutedAt() { return executedAt; }
}
