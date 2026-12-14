package minix.gateway.api;

import java.util.Map;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.http.converter.HttpMessageNotReadableException;
import org.springframework.web.bind.MethodArgumentNotValidException;
import org.springframework.web.bind.MissingServletRequestParameterException;
import org.springframework.web.bind.annotation.ExceptionHandler;
import org.springframework.web.bind.annotation.RestControllerAdvice;
import org.springframework.web.client.HttpClientErrorException;
import org.springframework.web.client.HttpServerErrorException;
import org.springframework.web.client.ResourceAccessException;
import org.springframework.web.method.annotation.HandlerMethodValidationException;
import org.springframework.web.method.annotation.MethodArgumentTypeMismatchException;

/** Every error is {"error": "..."}, as in docs/interfaces.md. */
@RestControllerAdvice
public class ApiErrors {

    private static final Logger log = LoggerFactory.getLogger(ApiErrors.class);

    @ExceptionHandler(MethodArgumentNotValidException.class)
    ResponseEntity<Map<String, String>> invalidBody(MethodArgumentNotValidException e) {
        var f = e.getBindingResult().getFieldErrors().get(0);
        return rejected(f.getField() + " " + f.getDefaultMessage());
    }

    @ExceptionHandler(HttpMessageNotReadableException.class)
    ResponseEntity<Map<String, String>> unreadable() {
        return rejected("body must be a JSON object");
    }

    @ExceptionHandler({HandlerMethodValidationException.class, MissingServletRequestParameterException.class,
            MethodArgumentTypeMismatchException.class})
    ResponseEntity<Map<String, String>> badParam(Exception e) {
        return error(HttpStatus.BAD_REQUEST, "invalid request parameter");
    }

    /** The engine said 400 or 404: pass its status and message through. */
    @ExceptionHandler(HttpClientErrorException.class)
    ResponseEntity<String> engineRejected(HttpClientErrorException e) {
        log.atWarn().setMessage("engine rejected request")
                .addKeyValue("event", e.getStatusCode().value() == 404 ? "cancel_rejected" : "order_rejected")
                .addKeyValue("reason", e.getResponseBodyAsString())
                .log();
        return ResponseEntity.status(e.getStatusCode())
                .header("Content-Type", "application/json")
                .body(e.getResponseBodyAsString());
    }

    @ExceptionHandler({ResourceAccessException.class, HttpServerErrorException.class})
    ResponseEntity<Map<String, String>> engineDown(Exception e) {
        log.atError().setMessage("engine unavailable")
                .addKeyValue("event", "engine_unavailable").addKeyValue("reason", e.getMessage())
                .log();
        return error(HttpStatus.SERVICE_UNAVAILABLE, "engine unavailable");
    }

    private ResponseEntity<Map<String, String>> rejected(String reason) {
        log.atWarn().setMessage("order rejected")
                .addKeyValue("event", "order_rejected").addKeyValue("reason", reason)
                .log();
        return error(HttpStatus.BAD_REQUEST, reason);
    }

    private static ResponseEntity<Map<String, String>> error(HttpStatus status, String message) {
        return ResponseEntity.status(status).body(Map.of("error", message));
    }
}
