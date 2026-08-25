-- The dev seed no longer creates accounts. A server anyone can reach is not a place for a login
-- whose password is printed in the source, and the game server's dev bit no longer depends on one:
-- every character made on a seeded server carries it (LoginService.onCreateCharacter).
--
-- What is left is the cleanup. Matched on the seeded SHA-1 hashes, so an account deliberately made
-- under either name with a password of its own stays.
DELETE FROM users
WHERE (username = 'admin' AND password_hash = 'd033e22ae348aeb5660fc2140aec35850c4da997')
   OR (username = 'test' AND password_hash = 'a94a8fe5ccb19ba61c4c0873d391e987982fbbd3');
