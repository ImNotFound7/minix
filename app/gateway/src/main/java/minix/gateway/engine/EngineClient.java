package minix.gateway.engine;

import java.time.Duration;

import com.fasterxml.jackson.databind.JsonNode;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.http.client.SimpleClientHttpRequestFactory;
import org.springframework.stereotype.Component;
import org.springframework.web.client.RestClient;

/**
 * Thin HTTP client for the C++ engine. Engine 4xx errors surface as HttpClientErrorException,
 * an unreachable engine as ResourceAccessException; ApiErrors maps both.
 */
@Component
public class EngineClient {

    private final RestClient http;

    public EngineClient(@Value("${minix.engine-url}") String engineUrl) {
        SimpleClientHttpRequestFactory factory = new SimpleClientHttpRequestFactory();
        factory.setConnectTimeout(Duration.ofSeconds(1));
        factory.setReadTimeout(Duration.ofSeconds(3));
        this.http = RestClient.builder().baseUrl(engineUrl).requestFactory(factory).build();
    }

    public EngineDtos.Order place(EngineDtos.PlaceOrder order) {
        return http.post().uri("/orders").body(order).retrieve().body(EngineDtos.Order.class);
    }

    public EngineDtos.Cancel cancel(long orderId) {
        return http.delete().uri("/orders/{id}", orderId).retrieve().body(EngineDtos.Cancel.class);
    }

    public JsonNode book(String symbol, int depth) {
        return http.get().uri("/book/{symbol}?depth={depth}", symbol, depth).retrieve().body(JsonNode.class);
    }
}
