package minix.gateway.api;

import java.util.List;
import java.util.Map;

import com.fasterxml.jackson.databind.JsonNode;
import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.Pattern;
import minix.gateway.engine.EngineClient;
import minix.gateway.service.OrderService;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RequestParam;
import org.springframework.web.bind.annotation.RestController;

@RestController
@RequestMapping("/api/v1")
public class MarketController {

    private static final String SYMBOL = "[A-Z0-9-]{1,32}";

    private final EngineClient engine;
    private final OrderService service;

    public MarketController(EngineClient engine, OrderService service) {
        this.engine = engine;
        this.service = service;
    }

    @GetMapping("/book/{symbol}")
    public JsonNode book(@PathVariable @Pattern(regexp = SYMBOL) String symbol,
                         @RequestParam(defaultValue = "10") @Min(1) @Max(1000) int depth) {
        return engine.book(symbol, depth);
    }

    @GetMapping("/trades")
    public Map<String, Object> trades(@RequestParam @Pattern(regexp = SYMBOL) String symbol,
                                      @RequestParam(required = false) @Min(1) @Max(10000) Integer limit) {
        List<OrderService.TradeView> trades = service.trades(symbol, limit);
        return Map.of("symbol", symbol, "trades", trades);
    }
}
