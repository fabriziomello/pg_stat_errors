-- complain if script is sourced in psql, rather than via ALTER EXTENSION
\echo Use "ALTER EXTENSION pg_stat_errors UPDATE TO '0.1'" to load this file. \quit

CREATE FUNCTION pg_stat_errors(
    OUT userid oid,
    OUT dbid oid,
    OUT error_level text,
    OUT error_code text,
    OUT backend_type text,
    OUT counter int8
)
RETURNS SETOF record
AS 'MODULE_PATHNAME', 'pg_stat_errors'
LANGUAGE C STRICT VOLATILE PARALLEL SAFE;
