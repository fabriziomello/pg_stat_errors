#include <postgres.h>

#include <fmgr.h>
#include "funcapi.h"
#include <miscadmin.h>
#include <utils/builtins.h>
#include <utils/elog.h>
#include <utils/hsearch.h>
#include "storage/lwlock.h"
#include "storage/shmem.h"
#include "storage/ipc.h"

PG_MODULE_MAGIC;

PG_FUNCTION_INFO_V1(pg_stat_errors);

typedef struct pgseHashKey
{
	Oid userid;
	Oid dbid;
	int elevel;
	int sqlerrcode;
	BackendType backend_type;
} pgseHashKey;

typedef struct pgseEntry
{
	pgseHashKey key; /* hash key of entry - MUST BE FIRST */
	int64 counter;
} pgseEntry;

static HTAB *pgse_hash = NULL;

static shmem_request_hook_type prev_shmem_request_hook = NULL;
static shmem_startup_hook_type prev_shmem_startup_hook = NULL;
static emit_log_hook_type prev_emit_log_hook = NULL;

static int pgse_max = 5000; /* max # errors to track */

static void
pg_stat_errors_log_hook(ErrorData *edata)
{
	bool found;
	pgseHashKey key;
	pgseEntry *entry;

	/* ignore successful executions */
	if (edata->sqlerrcode == ERRCODE_SUCCESSFUL_COMPLETION)
	{
		goto done;
	}

	key = (pgseHashKey){ .userid = GetUserId(),
						 .dbid = MyDatabaseId,
						 .elevel = edata->elevel,
						 .sqlerrcode = edata->sqlerrcode,
						 .backend_type = MyBackendType };
	entry = (pgseEntry *) hash_search(pgse_hash, &key, HASH_ENTER, &found);

	if (!found)
	{
		/* New entry */
		entry->counter = 1;
	}
	else
	{
		/* Existing entry */
		entry->counter += 1;
	}

done:
	if (prev_emit_log_hook)
		(*prev_emit_log_hook)(edata);
}

/*
 * Estimate shared memory space needed.
 */
static Size
pgse_memsize(void)
{
	Size size;

	size = MAXALIGN(0); // MAXALIGN(sizeof(pgseSharedState));
	size = add_size(size, hash_estimate_size(pgse_max, sizeof(pgseEntry)));

	return size;
}

static void
pgse_shmem_request(void)
{
	if (prev_shmem_request_hook)
		prev_shmem_request_hook();

	RequestAddinShmemSpace(pgse_memsize());
	RequestNamedLWLockTranche("pg_stat_errors", 1);
}

static void
pgse_shmem_startup(void)
{
	HASHCTL info;

	if (prev_shmem_startup_hook)
		prev_shmem_startup_hook();

	pgse_hash = NULL;

	/*
	 * Create or attach to the shared memory state, including hash table
	 */
	LWLockAcquire(AddinShmemInitLock, LW_EXCLUSIVE);

	info.keysize = sizeof(pgseHashKey);
	info.entrysize = sizeof(pgseEntry);
	pgse_hash =
		ShmemInitHash("pg_stat_errors hash", pgse_max, pgse_max, &info, HASH_ELEM | HASH_BLOBS);

	LWLockRelease(AddinShmemInitLock);
}

void
_PG_init(void)
{
	if (!process_shared_preload_libraries_in_progress)
		return;

	prev_emit_log_hook = emit_log_hook;
	emit_log_hook = pg_stat_errors_log_hook;
	prev_shmem_request_hook = shmem_request_hook;
	shmem_request_hook = pgse_shmem_request;
	prev_shmem_startup_hook = shmem_startup_hook;
	shmem_startup_hook = pgse_shmem_startup;
}

void
_PG_fini(void)
{
	emit_log_hook = prev_emit_log_hook;
}

#define pg_stat_errors_COLS 6

Datum
pg_stat_errors(PG_FUNCTION_ARGS)
{
	ReturnSetInfo *rsinfo = (ReturnSetInfo *) fcinfo->resultinfo;
	HASH_SEQ_STATUS hash_seq;
	pgseEntry *entry;

	/* hash table must exist already */
	if (!pgse_hash)
		ereport(ERROR,
				(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
				 errmsg("pg_stat_errors must be loaded via \"shared_preload_libraries\"")));

	InitMaterializedSRF(fcinfo, 0);

	hash_seq_init(&hash_seq, pgse_hash);
	while ((entry = hash_seq_search(&hash_seq)) != NULL)
	{
		Datum values[pg_stat_errors_COLS];
		bool nulls[pg_stat_errors_COLS];
		int i = 0;

		memset(values, 0, sizeof(values));
		memset(nulls, 0, sizeof(nulls));

		if (OidIsValid(entry->key.userid))
			values[i++] = ObjectIdGetDatum(entry->key.userid);
		else
			nulls[i++] = true;
		if (OidIsValid(entry->key.dbid))
			values[i++] = ObjectIdGetDatum(entry->key.dbid);
		else
			nulls[i++] = true;
		values[i++] = PointerGetDatum(cstring_to_text(error_severity(entry->key.elevel)));
		values[i++] = PointerGetDatum(cstring_to_text(unpack_sql_state(entry->key.sqlerrcode)));
		values[i++] = PointerGetDatum(cstring_to_text(GetBackendTypeDesc(entry->key.backend_type)));
		values[i++] = Int64GetDatum(entry->counter);

		tuplestore_putvalues(rsinfo->setResult, rsinfo->setDesc, values, nulls);
	}

	PG_RETURN_VOID();
}
