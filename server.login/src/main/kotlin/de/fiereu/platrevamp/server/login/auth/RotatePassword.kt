package de.fiereu.platrevamp.server.login.auth

/**
 * Replacing the password on an account that already exists.
 *
 * This is the only remediation there is for a credential that got out, and for most of this
 * server's life there was none: the verbs were create and delete, so the answer to a password
 * somebody else knew was to destroy the account and build another one, losing the account itself.
 * It matters more here than it would elsewhere because the rows written before the password column
 * was salted held the same value the wire carries, so any copy of the table taken back then can
 * still be signed in with, and hashing the live table since does nothing for an account whose
 * password never moves.
 *
 * Beside [CreateAccount] rather than inside [UserService] because it is two writes that have to go
 * together, and the pairing is the point rather than an implementation detail of either store.
 */
object RotatePassword {

  sealed class Outcome {
    data class Changed(val userId: Int, val username: String, val tokensRevoked: Int) : Outcome()

    data class Rejected(val reason: String) : Outcome()
  }

  /**
   * Give [username] a new password and sign it out everywhere.
   *
   * The remembered logins go with the password deliberately. One of them is proof of a password
   * that is now the old one, so keeping them would leave the account reachable by exactly whoever
   * made the rotation necessary, which is the whole exposure this is meant to end.
   */
  suspend fun rotate(
      users: UserService,
      tokens: RememberMeTokens,
      username: String,
      password: String,
  ): Outcome {
    CreateAccount.validatePassword(password)?.let {
      return Outcome.Rejected(it)
    }
    val name = username.trim().lowercase()
    val id = users.getUserId(name) ?: return Outcome.Rejected("no account called '$name'")
    if (!users.setPassword(id, password)) {
      return Outcome.Rejected("no account called '$name'")
    }
    return Outcome.Changed(id, name, tokens.revokeAll(id))
  }
}
