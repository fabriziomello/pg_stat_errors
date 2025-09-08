MODULES = pg_stat_error

REGRESS = pg_stat_error
REGRESS_OPTS = --temp-instance=tmp_check --temp-config=./pg_stat_error.conf

EXTENSION = pg_stat_error
DATA = pg_stat_error--0.1.sql
PGFILEDESC = 'pg_stat_error - PostgreSQL extension to track errors'

PG_CONFIG = pg_config
PGXS := $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)

format:
	find . -regex '.*\.\(c\|h\)' | xargs clang-format -i

.PHONY: format
