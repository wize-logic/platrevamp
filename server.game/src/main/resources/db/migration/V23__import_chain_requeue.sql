-- A settled chain put back in the queue by a moderator, once.

-- The worker never retries on its own: a divergence is the engine's word that these inputs did not
-- produce that save, and a crash or a queue that ran out of week says nothing about the player and
-- comes back on its own the next time they ask. What a moderator can do is put one settled chain
-- back to be replayed again -- after a worker outage, a lost binary since restored, a sandbox that
-- was misconfigured for an afternoon -- and the frontier makes that cheap, because every session
-- already agreed with is kept and the replay resumes from it. Once, because a chain that keeps
-- coming back is a moderator arguing with the engine, and the engine is the one that is right.

ALTER TABLE import_chains
  ADD COLUMN requeued_at TIMESTAMP,
  ADD COLUMN requeued_by VARCHAR(64);
