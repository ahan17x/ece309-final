# Final Project Design Log

Author: Ahan Shah

P2 and P3 code: my own.

Tools used: I didn't use AI for any part of this project except using ChatGPT to explain some concepts.

Timings are from a release build without the sanitizers.

## LRU cache

The cache is an unordered_map from each key to its node, plus a doubly linked list with head_ as the most recently used entry and tail_ as the least.

For a get that hits a node X in the middle, between P and N, the map lookup finds X. remove_from_list(X) sets P->next = N and N->prev = P and clears X's own prev and next. Then add_to_front(X) sets X->prev = nullptr, X->next = the old head, the old head's prev = X, and head_ = X. That's 8 pointer writes.

For a put with a new key when the cache is full, the lookup misses and the tail T comes off first. The node before it, Q, gets Q->next = nullptr, tail_ becomes Q, and T's prev and next get cleared. Then T's key is erased from the map, T is deleted, and the eviction count goes up. The new node goes on the front with the same 4 writes as in get, and its key goes into the map.

Neither one walks the list. Each does a few pointer writes and up to three O(1) hash map operations no matter how big the cache is, so both are O(1).

## Heap and top_k

top_k keeps a min-heap of at most k items, the k biggest seen so far, with the smallest of those on top. Each new item is compared to the top once. If it isn't bigger, nothing happens. If it is, the top gets popped and the new item pushed, and both are O(log k) since the heap never holds more than k items. That makes it O(n log k) with O(k) extra space, while sorting is O(n log n) because it orders all n items when I only need k.

On 100,000 random ints with k = 10, top_k took about 0.15 ms and std::sort took about 7 ms. I also counted comparisons. top_k used 100,610, barely more than n, while a comparison sort needs around 1.5 million.

## BST height

Inserting ids 1 to 1000 in order gives a height of 1000, and inserting the same ids shuffled gives 22. 10,000 random finds took about 13 ms on the in-order tree and about 0.5 ms on the shuffled one.

MemoryStore hands out ids 1, 2, 3 and so on, so every new id is bigger than everything in the tree. Insert always goes right, and the tree ends up as basically a linked list. A find then walks past about as many nodes as the id number, so it's O(n) instead of O(log n).

A self-balancing tree would fix this. An AVL tree stores a height in each node and rotates after inserts and removes, which keeps the height under about 1.44 log2 n even with sorted ids. For 1000 nodes that's about 14 instead of 1000.

## Three colors in DFS

White means a node hasn't been visited, gray means it's on the path the DFS is currently on, and black means it and everything it needs are done. An edge to a gray node goes back to something still in progress, so that's a cycle. An edge to a black node just means a different branch already finished it.

With only visited or not visited, you can't tell those apart. Say a needs b and c, and b and c both need d. The DFS goes a, b, d, finishes d and b, then goes to c. When c's edge reaches d, d is already visited. If visited counts as a cycle, it reports one that isn't there. If visited just means skip, a real cycle like a needs b and b needs a never gets caught.

## Inverted index vs linear scan

Average time per query (two-word queries, 10-word documents from 400 different words, median of three runs):

| Documents | Index | Linear scan | Speedup |
|---|---|---|---|
| 100 | 0.0007 ms | 0.098 ms | about 140x |
| 1,000 | 0.0030 ms | 1.16 ms | about 390x |
| 5,000 | 0.016 ms | 5.9 ms | about 370x |

The linear scan grows with the number of documents because it re-reads every document for every query. The index only looks at the documents listed under the query's words. With only 400 different words, each word is in about 1 of every 40 documents, so those lists also grow as documents are added, and the speedup levels off at a few hundred times. With real text, most words are rare, so the lists stay short and the gap keeps growing.

## Threat model

The default chain blocks shell tricks like `;`, `|` and `$(`, any program not on the allowlist, and rm -rf and sudo. It also asks before running git, make, g++ or python3, and limits the model to 5 commands a minute. It doesn't stop an allowed program from doing damage on its own. Once I say yes to python3, it can run any code, make runs whatever is in the Makefile, and since the pattern check only matches exact strings, a python3 -c command that builds "rm -rf" out of pieces gets past it. Also, cat has no path limit, so it could read ~/.ssh/id_rsa and send the key back to the model.

## What I would do differently

The policies only get the program name and the whole command as one string, so the pattern policy is too strict and too loose at once. It blocks harmless commands like grep "a|b" notes.txt but misses a python3 command that hides what it does. I'd pass each policy the actual list of arguments and add rules per program, like allowing git status but asking before git push, and only letting cat read files inside the workspace.
