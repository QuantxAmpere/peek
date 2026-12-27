peek_library(peek_blocks URI Peek.Blocks
  SOURCES FlowItem.cpp FlowItem.hpp FlowLayout.cpp FlowLayout.hpp FlowSource.hpp FrameClock.cpp FrameClock.hpp Ink.cpp Ink.hpp Outline.cpp Outline.hpp OutlineMaterial.cpp OutlineMaterial.hpp RowNumbers.cpp RowNumbers.hpp RowProvider.hpp RowsItem.cpp RowsItem.hpp Scroller.cpp Scroller.hpp TileCache.cpp TileCache.hpp TileMaterial.cpp TileMaterial.hpp TileNode.cpp TileNode.hpp TilePicture.cpp TilePicture.hpp TilePlan.cpp TilePlan.hpp
    TileProvider.hpp TileSource.hpp TileSurface.cpp TileSurface.hpp ZoomPan.cpp ZoomPan.hpp
  LIBRARIES peek_core peek_theme Qt6::Quick)

qt_add_shaders(peek_blocks peek_blocks_shaders BATCHABLE PRECOMPILE OPTIMIZED PREFIX /peek/blocks
  FILES shaders/outline.vert shaders/outline.frag shaders/tile.vert shaders/tile.frag)
