package minix.gateway.domain;

import java.util.List;

import org.springframework.data.domain.Limit;
import org.springframework.data.jpa.repository.JpaRepository;

public interface TradeRepository extends JpaRepository<TradeEntity, Long> {

    List<TradeEntity> findBySymbolOrderByIdAsc(String symbol);

    List<TradeEntity> findBySymbolOrderByIdDesc(String symbol, Limit limit);
}
