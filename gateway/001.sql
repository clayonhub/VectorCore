CREATE TABLE IF NOT EXISTS accounts(id bigserial PRIMARY KEY, username text UNIQUE NOT NULL);
CREATE TABLE IF NOT EXISTS keys(id bigserial PRIMARY KEY, owner bigint REFERENCES accounts NOT NULL, digest bytea UNIQUE NOT NULL);
