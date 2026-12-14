package minix.gateway.api;

import jakarta.validation.Valid;
import minix.gateway.engine.EngineDtos;
import minix.gateway.service.OrderService;
import org.springframework.web.bind.annotation.DeleteMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

@RestController
@RequestMapping("/api/v1/orders")
public class OrderController {

    private final OrderService service;

    public OrderController(OrderService service) {
        this.service = service;
    }

    @PostMapping
    public EngineDtos.Order place(@Valid @RequestBody OrderRequest request) {
        return service.place(request);
    }

    @DeleteMapping("/{orderId}")
    public EngineDtos.Cancel cancel(@PathVariable long orderId) {
        return service.cancel(orderId);
    }
}
