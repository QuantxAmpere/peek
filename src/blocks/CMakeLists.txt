peek_library(peek_blocks URI Peek.Blocks
  SOURCES FrameClock.cpp FrameClock.hpp Outline.cpp Outline.hpp OutlineMaterial.cpp OutlineMaterial.hpp Scroller.cpp Scroller.hpp TileCache.cpp TileCache.hpp TileNode.cpp TileNode.hpp TilePlan.cpp TilePlan.hpp
    TileProvider.hpp TileSource.hpp TileSurface.cpp TileSurface.hpp ZoomPan.cpp ZoomPan.hpp
  LIBRARIES peek_core Qt6::Quick)

qt_add_shaders(peek_blocks peek_blocks_shaders BATCHABLE PRECOMPILE OPTIMIZED PREFIX /peek/blocks
  FILES shaders/outline.vert shaders/outline.frag)
