CREATE EXTENSION IF NOT EXISTS pg_stat_errors;

\set VERBOSITY verbose

\set ON_ERROR_STOP 0
SELECT 1/0;
SELECT * FROM pg_stat_errors();
\set ON_ERROR_STOP 1
