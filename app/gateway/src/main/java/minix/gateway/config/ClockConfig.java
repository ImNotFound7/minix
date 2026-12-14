package minix.gateway.config;

import java.time.Clock;

import org.springframework.context.annotation.Bean;
import org.springframework.context.annotation.Configuration;

@Configuration
public class ClockConfig {

    // All timestamps in UTC; tests can swap in a fixed clock.
    @Bean
    public Clock clock() {
        return Clock.systemUTC();
    }
}
