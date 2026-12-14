package minix.gateway;

import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.anyLong;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.when;
import static org.springframework.test.web.servlet.request.MockMvcRequestBuilders.delete;
import static org.springframework.test.web.servlet.request.MockMvcRequestBuilders.get;
import static org.springframework.test.web.servlet.request.MockMvcRequestBuilders.post;
import static org.springframework.test.web.servlet.result.MockMvcResultMatchers.jsonPath;
import static org.springframework.test.web.servlet.result.MockMvcResultMatchers.status;

import java.math.BigDecimal;
import java.nio.charset.StandardCharsets;
import java.util.List;

import minix.gateway.api.MarketController;
import minix.gateway.api.OrderController;
import minix.gateway.engine.EngineClient;
import minix.gateway.engine.EngineDtos;
import minix.gateway.service.OrderService;
import org.junit.jupiter.api.Test;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.boot.test.autoconfigure.web.servlet.WebMvcTest;
import org.springframework.http.HttpHeaders;
import org.springframework.http.HttpStatus;
import org.springframework.http.MediaType;
import org.springframework.test.context.bean.override.mockito.MockitoBean;
import org.springframework.test.web.servlet.MockMvc;
import org.springframework.web.client.HttpClientErrorException;
import org.springframework.web.client.ResourceAccessException;

@WebMvcTest({OrderController.class, MarketController.class})
class OrderControllerTest {

    @Autowired
    MockMvc mvc;

    @MockitoBean
    OrderService service;

    @MockitoBean
    EngineClient engine;

    private static final String ORDER = """
            {"clientOrderId":"c-1","symbol":"MINX","side":"BUY","price":101.25,"qty":100}""";

    @Test
    void placeReturnsTheEngineResponse() throws Exception {
        when(service.place(any())).thenReturn(new EngineDtos.Order(1, "c-1", "MINX", "BUY",
                new BigDecimal("101.25"), 100, 100, "OPEN", List.of()));

        mvc.perform(post("/api/v1/orders").contentType(MediaType.APPLICATION_JSON).content(ORDER))
                .andExpect(status().isOk())
                .andExpect(jsonPath("$.orderId").value(1))
                .andExpect(jsonPath("$.price").value(101.25))
                .andExpect(jsonPath("$.status").value("OPEN"));
    }

    @Test
    void invalidOrderIsRejectedWithoutCallingTheEngine() throws Exception {
        mvc.perform(post("/api/v1/orders").contentType(MediaType.APPLICATION_JSON)
                        .content(ORDER.replace("\"BUY\"", "\"HOLD\"")))
                .andExpect(status().isBadRequest())
                .andExpect(jsonPath("$.error").value("side must be BUY or SELL"));
        mvc.perform(post("/api/v1/orders").contentType(MediaType.APPLICATION_JSON).content("nope"))
                .andExpect(status().isBadRequest())
                .andExpect(jsonPath("$.error").value("body must be a JSON object"));
        verify(service, never()).place(any());
    }

    @Test
    void engineDownGives503() throws Exception {
        when(service.place(any())).thenThrow(new ResourceAccessException("connection refused"));

        mvc.perform(post("/api/v1/orders").contentType(MediaType.APPLICATION_JSON).content(ORDER))
                .andExpect(status().isServiceUnavailable())
                .andExpect(jsonPath("$.error").value("engine unavailable"));
    }

    @Test
    void engine404IsPassedThrough() throws Exception {
        when(service.cancel(anyLong())).thenThrow(HttpClientErrorException.create(HttpStatus.NOT_FOUND, "Not Found",
                HttpHeaders.EMPTY, "{\"error\":\"order not found\"}".getBytes(StandardCharsets.UTF_8),
                StandardCharsets.UTF_8));

        mvc.perform(delete("/api/v1/orders/99"))
                .andExpect(status().isNotFound())
                .andExpect(jsonPath("$.error").value("order not found"));
    }

    @Test
    void badSymbolIsRejected() throws Exception {
        mvc.perform(get("/api/v1/trades").param("symbol", "bad symbol"))
                .andExpect(status().isBadRequest());
    }
}
