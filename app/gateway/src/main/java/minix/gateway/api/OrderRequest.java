package minix.gateway.api;

import java.math.BigDecimal;

import jakarta.validation.constraints.DecimalMax;
import jakarta.validation.constraints.Max;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.NotNull;
import jakarta.validation.constraints.Pattern;
import jakarta.validation.constraints.Positive;
import jakarta.validation.constraints.Size;

/** Field rules from docs/interfaces.md, checked before the engine is called. */
public record OrderRequest(
        @NotBlank @Size(max = 64) String clientOrderId,
        @NotNull @Pattern(regexp = "[A-Z0-9-]{1,32}", message = "must be 1-32 characters of A-Z, 0-9 or -") String symbol,
        @NotNull @Pattern(regexp = "BUY|SELL", message = "must be BUY or SELL") String side,
        @NotNull @Positive @DecimalMax("1000000000") BigDecimal price,
        @NotNull @Min(1) @Max(1_000_000) Long qty) {
}
