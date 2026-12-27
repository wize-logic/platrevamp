package de.fiereu.platrevamp.codegen

import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import java.io.File

class DecompTablesTest :
    FunSpec({
      test("an enum counts from zero, past comments and explicit values") {
        val header = File.createTempFile("items", ".h").apply { deleteOnExit() }
        header.writeText(
            """
            #define ITEM_LIST_END 0xFFFF
            enum {
                ITEM_NONE,

                // Balls
                ITEM_MASTER_BALL, // the first one
                ITEM_POTION = 13,
                ITEM_ANTIDOTE,
                ITEMS_COUNT
            };
            enum { ITEM_OTHER };
            """
                .trimIndent())

        enumTable(header, "ITEM_") shouldBe
            mapOf(
                "ITEM_NONE" to 0,
                "ITEM_MASTER_BALL" to 1,
                "ITEM_POTION" to 13,
                "ITEM_ANTIDOTE" to 14)
      }
    })
