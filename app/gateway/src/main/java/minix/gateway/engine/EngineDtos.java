package minix.gateway.engine;

import java.math.BigDecimal;
import java.util.List;

/** JSON shapes of the engine API (docs/interfaces.md, section 1). The gateway returns them unchanged. */
public final class EngineDtos {

    private EngineDtos() {
    }

    public record PlaceOrder(String clientOrderId, String symbol, String side, BigDecimal price, long qty) {
    }

    public record Trade(long tradeId, String symbol, long buyOrderId, long sellOrderId, String buyClientOrderId,
                        String sellClientOrderId, BigDecimal price, long qty) {
    }

    public record Order(long orderId, String clientOrderId, String symbol, String side, BigDecimal price, long qty,
                        long remaining, String status, List<Trade> fills) {
    }

    public record Cancel(long orderId, String status, long cancelledQty) {
    }
}
