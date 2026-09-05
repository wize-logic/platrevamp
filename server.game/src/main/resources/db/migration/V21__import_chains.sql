-- The sessions behind an import, and how far this server has replayed them itself.

-- An import is believed the moment it lands and marked while it is. What can take the mark off is
-- one thing only: replaying the play that produced it, on this server's own copy of the binary,
-- and getting the same save image out. A chain is the sessions between a point this server already
-- trusts and the one being asked about.

-- The frontier is the whole reason this is a table and not a column. A boot image the client
-- supplies is worth nothing -- a save edited at the boot of a link replays byte for byte from the
-- edited image, because those inputs genuinely did produce that quit from it, and the only trace is
-- a hash the client also wrote. So no replay ever starts from an image that arrived: it starts from
-- the anchor, and every later link starts from the image the replay before it PRODUCED. The
-- frontier is how far that has got, and it only ever moves forward, so each link is replayed at
-- most once in a character's life.

CREATE TABLE import_chains (
  id             BIGINT      NOT NULL PRIMARY KEY,
  character_id   BIGINT      NOT NULL REFERENCES characters (id) ON DELETE CASCADE,
  -- The import this chain is the evidence for. The verdict lands on that row; this one holds the
  -- work behind it.
  import_id      BIGINT      REFERENCES character_imports (id) ON DELETE SET NULL,
  uploaded_at    TIMESTAMP   NOT NULL,
  -- What the chain claims to start from: the hash of an export this server itself wrote, or NULL,
  -- which is a character played from a New Game and is a root with nothing in it to check. Anything
  -- else has no anchor and can never clear the mark, however honestly it was played.
  anchor_sha256  VARCHAR(64),
  link_count     INT         NOT NULL,
  -- The sum of the links' end frames. The caps are read in frames because that is what a replay
  -- costs; hours are only how the operator writes them down.
  frame_total    BIGINT      NOT NULL,
  -- The last ordinal the worker replayed and agreed with, or -1 for nothing yet, together with the
  -- image it ended holding. That image is the only boot state any later link is allowed.
  verified_link  INT         NOT NULL,
  frontier_image BYTEA,
  -- PENDING until the worker answers; then VERIFIED, DIVERGED, INCONCLUSIVE or UNVERIFIABLE.
  verdict        VARCHAR(16) NOT NULL,
  verdict_reason VARCHAR(256),
  diverged_link  INT,
  diverged_frame BIGINT,
  -- What the player paid for the replay, and what is left to give back. A verdict that says nothing
  -- about them -- a crash here, a queue that ran out of week -- returns it; a divergence does not.
  fee_paid       INT         NOT NULL,
  fee_refunded   INT         NOT NULL,
  settled_at     TIMESTAMP
);

CREATE INDEX import_chains_by_character ON import_chains (character_id, uploaded_at);

-- One offline session. The recording is the session: a few bytes a button, a couple of hundred
-- kilobytes an hour of play, and the thing that is replayed. The hashes are the client's word and
-- decide nothing on their own -- they are what a replay is compared AGAINST, which is the only use
-- a hash the client wrote can honestly be put to.

CREATE TABLE import_chain_links (
  chain_id         BIGINT      NOT NULL REFERENCES import_chains (id) ON DELETE CASCADE,
  ordinal          INT         NOT NULL,
  -- Which build played it. The worker keeps one pinned binary per shipped revision; a link naming
  -- one it does not have cannot be replayed and says so rather than being replayed by the wrong
  -- engine, which would diverge for a reason that is nobody's fault.
  revision         INT,
  rtc              TIMESTAMP   NOT NULL,
  boot_sha256      VARCHAR(64),
  recording_sha256 VARCHAR(64),
  quit_sha256      VARCHAR(64),
  -- Absent when the session ended by crash. The worker then runs to the last input's frame plus a
  -- margin, because a save completes within that of the press that confirmed it and the file cannot
  -- change again without input.
  end_frame        BIGINT,
  recording        BYTEA       NOT NULL,
  PRIMARY KEY (chain_id, ordinal)
);
