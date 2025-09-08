MODULES = pg_stat_errors

REGRESS = pg_stat_errors
REGRESS_OPTS = --temp-instance=tmp_check --temp-config=./pg_stat_errors.conf

EXTENSION = pg_stat_errors
DATA = pg_stat_errors--0.1.sql
PGFILEDESC = 'pg_stat_errors - PostgreSQL extension to track errors'

PG_CONFIG = pg_config
PGXS := $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)

format:
	find . -regex '.*\.\(c\|h\)' | xargs clang-format -i

.PHONY: format
