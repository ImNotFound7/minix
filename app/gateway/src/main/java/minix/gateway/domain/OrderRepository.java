package minix.gateway.domain;

import java.util.Optional;

import org.springframework.data.jpa.repository.JpaRepository;

public interface OrderRepository extends JpaRepository<OrderEntity, Long> {

    /** The newest open order with this engine id (ids repeat across engine releases). */
    Optional<OrderEntity> findFirstBySeqAndStatusOrderByIdDesc(long seq, String status);
}
