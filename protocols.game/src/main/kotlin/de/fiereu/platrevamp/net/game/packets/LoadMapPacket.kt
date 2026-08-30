package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.*
import de.fiereu.platrevamp.common.Tile2D
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.EncounterType
import de.fiereu.platrevamp.common.enums.Lighting
import de.fiereu.platrevamp.common.enums.MapType
import de.fiereu.platrevamp.common.enums.Weather
import de.fiereu.platrevamp.common.utils.gzipDecompress
import de.fiereu.platrevamp.common.utils.isNdsRegion
import de.fiereu.platrevamp.net.game.codecs.Tile2DCodec

sealed interface MapData {
  /**
   * A pair of halfwords from the list an NDS map carries ahead of its scene. The client keeps them
   * in a short-keyed map; what they select is not established, so they are carried as they arrive.
   */
  data class NdsUnknownPair(val key: Short, val value: Short)

  data class NdsMapData(
      val lighting: Lighting,
      val weather: Weather,
      val mapType: MapType,
      /**
       * The halfword ahead of the pair list. Unnamed; the client keeps it and defaults it to -1.
       */
      val unknown: Short = 0,
      val unknownPairs: List<NdsUnknownPair> = emptyList(),
  ) : MapData

  data class GbaConnection(
      val direction: Direction,
      val unknown: Int,
      val targetBank: Int,
      val targetMap: Int,
  )

  data class GbaMapData(
      val width: Int,
      val height: Int,
      val paletteIdx1: Int,
      val paletteIdx2: Int,
      val borderWidth: Int,
      val borderHeight: Int,
      val unknownShort: Int = 0,
      val unknownByte: Int = 0,
      val borderTiles: List<Tile2D>,
      val lighting: Lighting,
      val weather: Weather,
      val mapType: MapType,
      val encounterType: EncounterType,
      val connections: List<GbaConnection> = emptyList(),
  ) : MapData {
    init {
      require(borderWidth * borderHeight == borderTiles.size) {
        "borderTiles size doesnt match dimensions"
      }
      require(borderWidth * borderHeight > 0) { "BorderWidth & Height must be greater than zero" }
    }
  }
}

data class LoadMapPacket(
    val reloadPlayer: Boolean,
    val deleteCache: Boolean,
    val regionId: Int,
    val bankId: Int,
    val mapId: Int,
    val mapData: MapData,
) {
  init {
    when (mapData) {
      is MapData.NdsMapData -> require(isNdsRegion(regionId)) { "MapData is invalid" }
      is MapData.GbaMapData -> require(!isNdsRegion(regionId)) { "MapData is invalid" }
    }
  }
}

private val ConnectionDirectionCodec: Codec<Direction> =
    enumBy(U8, lookup = { Direction.entries[it - 1] }, keyOf = { it.ordinal + 1 })

private object GbaConnectionCodec : PacketCodec<MapData.GbaConnection>() {
  override fun CodecScope<MapData.GbaConnection>.body() =
      MapData.GbaConnection(
          direction = field(ConnectionDirectionCodec) { it.direction },
          unknown = field(S32LE, MapData.GbaConnection::unknown),
          targetBank = field(U8, MapData.GbaConnection::targetBank),
          targetMap = field(U8, MapData.GbaConnection::targetMap),
      )
}

private object NdsUnknownPairCodec : PacketCodec<MapData.NdsUnknownPair>() {
  override fun CodecScope<MapData.NdsUnknownPair>.body() =
      MapData.NdsUnknownPair(
          key = field(S16LE, MapData.NdsUnknownPair::key),
          value = field(S16LE, MapData.NdsUnknownPair::value),
      )
}

private val NdsUnknownPairListPrefixedU8: Codec<List<MapData.NdsUnknownPair>> =
    NdsUnknownPairCodec.listPrefixed(U8)

private val GbaConnectionListPrefixedU8: Codec<List<MapData.GbaConnection>> =
    object : Codec<List<MapData.GbaConnection>> {
      override fun read(buf: ReadBuffer): List<MapData.GbaConnection> {
        val n = U8.read(buf)
        return List(n) { GbaConnectionCodec.read(buf) }
      }

      override fun write(buf: WriteBuffer, value: List<MapData.GbaConnection>) {
        U8.write(buf, value.size)
        value.forEach { GbaConnectionCodec.write(buf, it) }
      }
    }

object LoadMapPacketCodec : PacketCodec<LoadMapPacket>() {
  override fun CodecScope<LoadMapPacket>.body(): LoadMapPacket {
    val flags =
        field(U8) {
          var f = 0
          if (it.deleteCache) f = f or 1
          if (it.reloadPlayer) f = f or 2
          f
        }
    val deleteCache = (flags and 1) != 0
    val reloadPlayer = (flags and 2) != 0
    val regionId = field(U8, LoadMapPacket::regionId)
    val bankId = field(U8, LoadMapPacket::bankId)
    val mapId = field(U8, LoadMapPacket::mapId)
    field(S8) { 0 }
    val mapData: MapData =
        if (isNdsRegion(regionId)) {
          val getNds: (LoadMapPacket) -> MapData.NdsMapData = {
            it.mapData as? MapData.NdsMapData
                ?: throw MalformedPacketException("expected NdsMapData for region $regionId")
          }
          val unknown = field(S16LE) { getNds(it).unknown }
          val unknownPairs = field(NdsUnknownPairListPrefixedU8) { getNds(it).unknownPairs }
          val lighting = Lighting.entries[field(U8) { getNds(it).lighting.ordinal }]
          val weather = Weather.entries[field(U8) { getNds(it).weather.ordinal }]
          val mapType = MapType.entries[field(U8) { getNds(it).mapType.ordinal }]
          MapData.NdsMapData(lighting, weather, mapType, unknown, unknownPairs)
        } else {
          val getGba: (LoadMapPacket) -> MapData.GbaMapData = {
            it.mapData as? MapData.GbaMapData
                ?: throw MalformedPacketException("expected GbaMapData for region $regionId")
          }
          val width = field(S32LE) { getGba(it).width }
          val height = field(S32LE) { getGba(it).height }
          val paletteIdx1 = field(S32LE) { getGba(it).paletteIdx1 }
          val paletteIdx2 = field(S32LE) { getGba(it).paletteIdx2 }
          val borderWidth = field(U8) { getGba(it).borderWidth }
          val borderHeight = field(U8) { getGba(it).borderHeight }
          val unknownShort = field(S16LE) { getGba(it).unknownShort.toShort() }.toInt()
          val unknownByte = field(U8) { getGba(it).unknownByte }
          val lighting = Lighting.entries[field(U8) { getGba(it).lighting.ordinal }]
          val weather = Weather.entries[field(U8) { getGba(it).weather.ordinal }]
          val mapType = MapType.entries[field(U8) { getGba(it).mapType.ordinal }]
          val encounterType = EncounterType.entries[field(U8) { getGba(it).encounterType.ordinal }]
          val borderTiles =
              List(borderWidth * borderHeight) {
                field(Tile2DCodec) { entry -> getGba(entry).borderTiles[it] }
              }
          val hasCompressed = field(Bool) { false }
          if (hasCompressed) {
            val size = field(S32LE) { 0 }
            val compressed = field(FixedReadBytes(size)) { ByteArray(0) }
            compressed.gzipDecompress()
          }
          val connections = field(GbaConnectionListPrefixedU8) { getGba(it).connections }
          val hasTrailer = field(Bool) { false }
          if (hasTrailer) {
            field(S64LE) { 0L }
            field(Utf16LeNullTerminated) { "" }
          }
          MapData.GbaMapData(
              width = width,
              height = height,
              paletteIdx1 = paletteIdx1,
              paletteIdx2 = paletteIdx2,
              borderWidth = borderWidth,
              borderHeight = borderHeight,
              unknownShort = unknownShort,
              unknownByte = unknownByte,
              borderTiles = borderTiles,
              lighting = lighting,
              weather = weather,
              mapType = mapType,
              encounterType = encounterType,
              connections = connections,
          )
        }
    return LoadMapPacket(reloadPlayer, deleteCache, regionId, bankId, mapId, mapData)
  }
}

/**
 * The bytes a length field in front of it already named, read only if the frame really holds them.
 *
 * The length here is a signed 32-bit field off the wire, unlike every other blob on this protocol,
 * which is prefixed by a U8 or a U16LE and goes through the shared `bytesPrefixed`. Sizing an
 * allocation from it directly was an out of memory in one packet: this codec is registered for both
 * directions, and a decode runs on any frame whose opcode is known, before a handler is looked up
 * and before the session has authenticated, so an unnamed peer could send forty bytes that said two
 * billion and have the server go and look for them. The same shape has been fixed twice before
 * here, on the input batch and on the chunked transfer.
 *
 * A frame cannot be wider than the framing layer's ceiling, so what is left in the buffer is the
 * only honest upper bound there is, and a length past it describes a packet nobody sent.
 */
private fun FixedReadBytes(n: Int): Codec<ByteArray> =
    object : Codec<ByteArray> {
      override fun read(buf: ReadBuffer): ByteArray {
        if (n < 0) throw MalformedPacketException("negative compressed length: $n")
        val remaining = buf.remaining()
        if (n > remaining) {
          throw MalformedPacketException("compressed length $n, frame holds $remaining")
        }
        val arr = ByteArray(n)
        if (n > 0) buf.readBytes(arr)
        return arr
      }

      override fun write(buf: WriteBuffer, value: ByteArray) {
        error("FixedReadBytes is read-only")
      }
    }
