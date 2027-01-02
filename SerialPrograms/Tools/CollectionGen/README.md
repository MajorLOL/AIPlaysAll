# CollectionGen

Writes `Source/AIPlaysAll/Resources/collection/collection.json`: which Pokemon each Pokemon game
and version has, and how to get each one. The page **Collection** of AIPlaysAll reads it.

    python3 collection_gen.py <folder for the downloads> ../../Source/AIPlaysAll/Resources/collection/collection.json

It needs Python 3 only, and downloads its source once: PokeAPI's tables (BSD 3-Clause), at the
commit that is named at the top of the script.

- PokeAPI has no wild Pokemon of Brilliant Diamond and Shining Pearl, Legends: Arceus, Scarlet and
  Violet, and Legends: Z-A. What is only in one version there is in `EXCLUSIVE` in the script.
- A few lines of PokeAPI are wrong for a version; the script repairs them, each with the reason.
- The unit tests `AIPlaysAll::Collection` compare the result with `Pokemon/Pokemon_TradeGuide`,
  which was made on its own.
