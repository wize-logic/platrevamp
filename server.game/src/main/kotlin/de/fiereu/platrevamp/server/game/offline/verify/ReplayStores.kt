package de.fiereu.platrevamp.server.game.offline.verify

import de.fiereu.platrevamp.server.game.storage.ChainRepository
import de.fiereu.platrevamp.server.game.storage.ExportRepository
import de.fiereu.platrevamp.server.game.storage.ImportRepository
import de.fiereu.platrevamp.server.game.storage.RequestRepository
import javax.inject.Inject

/** The four tables verification reads and writes, gathered so a provider has one thing to name. */
class ReplayStores
@Inject
constructor(
    val chains: ChainRepository,
    val imports: ImportRepository,
    val exports: ExportRepository,
    val requests: RequestRepository,
)
