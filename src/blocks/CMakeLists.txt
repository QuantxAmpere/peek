peek_library(peek_blocks URI Peek.Blocks
  SOURCES FrameClock.cpp FrameClock.hpp Scroller.cpp Scroller.hpp TileCache.cpp TileCache.hpp TilePlan.cpp TilePlan.hpp
    TileProvider.hpp TileSource.hpp TileSurface.cpp TileSurface.hpp ZoomPan.cpp ZoomPan.hpp
  LIBRARIES peek_core Qt6::Quick)
