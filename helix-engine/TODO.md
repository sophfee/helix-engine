# Todo

# Refactoring the Update/Render methods of components   
* **Problem:** Every frame, the entire scene tree is crawled from the top down (not so efficient)
* **Solution A:** Switch to a SlotPool (or similar) system that has components (or Entities and crawl down from entities) submit