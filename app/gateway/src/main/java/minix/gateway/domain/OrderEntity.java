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
@Table(name = "orders")
public class OrderEntity {

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long id;

    @Column(name = "client_order_id", nullable = false, length = 64)
    private String clientOrderId;

    @Column(nullable = false, length = 32)
    private String symbol;

    @Column(nullable = false, length = 4)
    private String side;

    @Column(nullable = false, precision = 18, scale = 4)
    private BigDecimal price;

    @Column(nullable = false)
    private long qty;

    @Column(nullable = false)
    private long remaining;

    /** The engine's orderId. Not unique: the engine restarts ids on every release. */
    @Column(nullable = false)
    private long seq;

    @Column(nullable = false, length = 10)
    private String status;

    @Column(name = "created_at", nullable = false)
    private Instant createdAt;

    protected OrderEntity() {
    }

    public OrderEntity(String clientOrderId, String symbol, String side, BigDecimal price, long qty, long remaining,
                       long seq, String status, Instant createdAt) {
        this.clientOrderId = clientOrderId;
        this.symbol = symbol;
        this.side = side;
        this.price = price;
        this.qty = qty;
        this.remaining = remaining;
        this.seq = seq;
        this.status = status;
        this.createdAt = createdAt;
    }

    /** A resting order was hit by a trade. */
    public void fill(long tradedQty) {
        remaining = Math.max(0, remaining - tradedQty);
        if (remaining == 0) {
            status = "FILLED";
        }
    }

    public void cancel() {
        status = "CANCELLED";
    }

    public Long getId() { return id; }
    public String getClientOrderId() { return clientOrderId; }
    public String getSymbol() { return symbol; }
    public String getSide() { return side; }
    public BigDecimal getPrice() { return price; }
    public long getQty() { return qty; }
    public long getRemaining() { return remaining; }
    public long getSeq() { return seq; }
    public String getStatus() { return status; }
    public Instant getCreatedAt() { return createdAt; }
}
