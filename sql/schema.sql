DROP TABLE IF EXISTS items;

CREATE TABLE items (
    id BIGSERIAL PRIMARY KEY,
    sig BIGINT NOT NULL,
    payload BYTEA NOT NULL
);

CREATE INDEX idx_items_sig ON items(sig);
