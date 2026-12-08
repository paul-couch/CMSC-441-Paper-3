// SortingExperiment.cpp
// Paul Couch - CMSC 441 - Empirical analysis of sorting algorithms
// Compile: g++ -O3 -march=native -std=c++17 SortingExperiment.cpp -o sortExp
// Run:     ./sortExp            (writes results.csv next to the program)

#include <iostream>   // cout for the display suite
#include <fstream>    // ofstream for the csv results
#include <iomanip>    // setw / setprecision for neat tables
#include <vector>     // vector holds the data sets
#include <random>     // mt19937 for the random data
#include <chrono>     // high_resolution_clock for timing
#include <algorithm>  // std::sort used only to check our answers
#include <cstring>    // memmove / memcpy for fast block shifts and copies
#include <cmath>      // log2 for the quick sort depth limit
#include <string>     // names of the algorithms

using namespace std;
using namespace std::chrono;

// small subarrays get handed to insertion sort below this size
const int CUTOFF = 32;

// values are drawn from 0 .. MAX_VALUE so counting sort has a fixed range k
const int MAX_VALUE = 1000000;

// how many random data sets we average over for every n
const int TRIALS = 10;

// holds the timing results for one algorithm at one size n
struct Metrics
{
    string name;          // which algorithm
    long long n;          // array size
    double avgMs;         // average running time over the trials (ms)
    double minMs;         // fastest trial (ms)
    double maxMs;         // slowest trial (ms)
    bool correct;         // did every trial come out sorted
};

//ALGORITHMS FOR QUADRATIC SORTS

/** Algorithm 1: Selection Sort (double-ended)
    Efficiency Class: Theta(n^2) time in every case, O(1) extra space
    Improvement: each pass finds BOTH the min and the max, so we only
    make about n/2 passes, and we skip a swap when the item is already in place */
void selectionSort(int* a, int n)
{
    int left = 0;           // first unsorted slot
    int right = n - 1;      // last unsorted slot
    while (left < right)    // keep going until the two ends meet
    {
        int minIdx = left;  // best guess for the smallest so far
        int maxIdx = left;  // best guess for the biggest so far
        for (int i = left + 1; i <= right; i++)   // scan the unsorted middle
        {
            if (a[i] < a[minIdx])
            {
                minIdx = i;   // found a new smallest
            }
            else if (a[i] > a[maxIdx])
            {
                maxIdx = i;   // found a new biggest
            }
        }
        if (minIdx != left)                 // only swap if it actually moves
        {
            swap(a[left], a[minIdx]);       // put the min at the front
        }
        if (maxIdx == left)                 
        {
            maxIdx = minIdx;                // the max was sitting at the front so it just got moved to minIdx
        }
        if (maxIdx != right)                // only swap if it actually moves
        {
            swap(a[right], a[maxIdx]);      // put the max at the back
        }
        left++;     // front slot is done
        right--;    // back slot is done
    }
}

/** Algorithm 2: Insertion Sort (binary insertion + memmove)
    Efficiency Class: O(n^2) worst/average (shifting), O(n log n) comparisons, O(1) extra space
    Improvements: binary search finds where the key goes (log i comparisons
    instead of up to i), the whole block is shifted over with one memmove,
    and if the key is already >= everything before it we skip it right away */
void insertionSortRange(int* a, int lo, int hi) // plain linear version, used by merge sort and quick sort for pieces of <= CUTOFF
{
    
    for (int i = lo + 1; i <= hi; i++)      // grow the sorted part one item at a time
    {
        int key = a[i];                     // item we are inserting
        int j = i - 1;                      // start comparing with the item to its left
        while (j >= lo && a[j] > key)       // continue until we find a smaller-or-equal item
        {
            a[j + 1] = a[j];                // move bigger item right
            j--;                            // look one index further left
        }
        a[j + 1] = key;                     // insert key into correct position
    }
}

void insertionSort(int* a, int n)
{
    for (int i = 1; i < n; i++)             // grow the sorted part a[0..i-1] one item at a time
    {
        int key = a[i];                     // item we are inserting
        if (a[i - 1] <= key)
        {
            continue;                       // already bigger than everything before it, stop early for better efficiency
        }
        int lo = 0;                         // low end
        int hi = i - 1;                     // we know a[i-1] > key, so the answer is somewhere in 0..i-1
        while (lo < hi)                     // find the first item bigger than key
        {
            int mid = lo + (hi - lo) / 2;   // middle of the range
            if (a[mid] <= key)
            {
                lo = mid + 1;               // key goes after mid (<= keeps it stable)
            }
            else
            {
                hi = mid;                   // key goes at mid or before it
            }
        }
        memmove(a + lo + 1, a + lo, (i - lo) * sizeof(int));   // shift the whole block right in one go
        a[lo] = key;                        // drop the key into its spot
    }
}

//ALGORITHMS FOR DIVIDE AND CONQUER SORTS

/** Algorithm 3: Merge Sort (top-down, tuned)
    Efficiency Class: Theta(n log n) time in every case, Theta(n) extra space
    Improvements: one buffer allocated once (not per call), insertion sort
    for pieces of size <= CUTOFF, skip the merge when the halves are already
    in order, and only copy the LEFT half into the buffer when merging */
void mergeSortRec(int* a, int* buf, int lo, int hi)
{
    if (hi - lo + 1 <= CUTOFF)              // tiny piece, use insertion sort instead
    {
        insertionSortRange(a, lo, hi);
        return;
    }
    int mid = lo + (hi - lo) / 2;           // split point (no overflow)
    mergeSortRec(a, buf, lo, mid);          // sort the left half
    mergeSortRec(a, buf, mid + 1, hi);      // sort the right half
    if (a[mid] <= a[mid + 1])               // halves already in order, nothing to merge
    {
        return;
    }
    int leftLen = mid - lo + 1;                          // size of the left half
    memcpy(buf, a + lo, leftLen * sizeof(int));          // copy only the left half out
    int i = 0;          // pointer into the copied left half
    int j = mid + 1;    // pointer into the right half (still in a)
    int k = lo;         // where the next output goes
    while (i < leftLen && j <= hi)          // both halves still have items
    {
        if (buf[i] <= a[j])                 // <= keeps the sort stable
        {
            a[k++] = buf[i++];              // take from the left
        }
        else
        {
            a[k++] = a[j++];                // take from the right
        }
    }
    while (i < leftLen)                     // leftovers from the left half
    {
        a[k++] = buf[i++];
    }
    // leftovers from the right half are already in the right place
}

void mergeSort(int* a, int n) //recursive helper
{
    if (n < 2)
    {
        return;     // nothing to sort
    }
    vector<int> buf(n / 2 + 1);             // one buffer, half the size, reused everywhere
    mergeSortRec(a, buf.data(), 0, n - 1);  // start recursion
}

void heapSort(int* a, int n);   // defined below, quick sort falls back to it

/** Algorithm 4: Quick Sort (introsort: median-of-3, Hoare partition, heap sort fallback)
    Efficiency Class: Theta(n log n) average AND O(n log n) worst, O(log n) extra stack space
    Improvements: median-of-three pivot, Hoare partitioning (fewer swaps and
    handles duplicates well), insertion sort for small pieces, recurse on the
    SMALLER side and loop on the bigger one so the stack stays O(log n), and if
    the recursion goes deeper than 2*log2(n) we switch that piece to heap sort,
    so a bad run of pivots can never make it O(n^2) */
int medianOfThree(int* a, int lo, int hi)
{
    int mid = lo + (hi - lo) / 2;           // middle index
    if (a[mid] < a[lo])
    {
        swap(a[mid], a[lo]);                // order lo and mid
    }
    if (a[hi] < a[lo])
    {
        swap(a[hi], a[lo]);                 // smallest of the three now at lo
    }
    if (a[hi] < a[mid])
    {
        swap(a[hi], a[mid]);                // median now at mid
    }
    return a[mid];                          // use the median as the pivot value
}

void quickSortRec(int* a, int lo, int hi, int depthLeft)
{
    while (hi - lo + 1 > CUTOFF)            // big piece, keep partitioning
    {
        if (depthLeft == 0)                 // too many bad splits in a row
        {
            heapSort(a + lo, hi - lo + 1);  // heap sort this piece, guaranteed n log n
            return;
        }
        depthLeft--;                        // used up one level of depth
        int pivot = medianOfThree(a, lo, hi);   // decent pivot, avoids sorted-input worst case
        int i = lo - 1;     // left scanner
        int j = hi + 1;     // right scanner
        while (true)        // Hoare partition
        {
            do { i++; } while (a[i] < pivot);   // find a big item on the left
            do { j--; } while (a[j] > pivot);   // find a small item on the right
            if (i >= j)
            {
                break;      // scanners crossed, partition done
            }
            swap(a[i], a[j]);   // put both items on the correct side
        }
        if (j - lo < hi - j)                // left side is smaller
        {
            quickSortRec(a, lo, j, depthLeft);      // recurse on the small side
            lo = j + 1;                     // loop on the big side
        }
        else                                // right side is smaller
        {
            quickSortRec(a, j + 1, hi, depthLeft);  // recurse on the small side
            hi = j;                         // loop on the big side
        }
    }
    insertionSortRange(a, lo, hi);          // finish the small piece
}

void quickSort(int* a, int n)
{
    if (n < 2)
    {
        return;     // nothing to sort
    }
    int depthLimit = 2 * (int)log2(n);      // normal quick sort never goes much deeper than log2(n)
    quickSortRec(a, 0, n - 1, depthLimit);  // sort the whole array
}

//ALGORITHMS FOR HEAP AND DISTRIBUTION SORTS

/** Algorithm 5: Heap Sort (bottom-up heap sort: Floyd build + leaf search sift-down)
    Efficiency Class: Theta(n log n) time in every case, O(1) extra space
    Improvements: build the heap bottom-up in O(n) (Floyd), move a "hole"
    instead of swapping (one write per level instead of three), and use
    bottom-up sifting: the item at the root after each swap came from the
    bottom so it almost always belongs near the bottom again, so we first run
    the hole all the way down to a leaf with ONE comparison per level (which
    child is bigger), then climb back up the few levels needed. Normal sift-down
    uses TWO comparisons per level, so this cuts comparisons about in half */
void siftDown(int* a, int start, int n)
{
    int value = a[start];                   // item that is sinking
    int hole = start;                       // current empty spot
    int child = 2 * hole + 1;               // left child
    while (child < n)                       // go all the way down to a leaf
    {
        if (child + 1 < n && a[child + 1] > a[child])
        {
            child++;                        // right child is bigger, use it
        }
        a[hole] = a[child];                 // pull the bigger child up into the hole
        hole = child;                       // hole moves down a level
        child = 2 * hole + 1;               // next left child
    }
    while (hole > start)                    // now climb back up to where value belongs
    {
        int parent = (hole - 1) / 2;        // parent of the hole
        if (a[parent] >= value)
        {
            break;                          // parent is bigger, value goes here
        }
        a[hole] = a[parent];                // pull the smaller parent down
        hole = parent;                      // hole moves up a level
    }
    a[hole] = value;                        // drop the value into the hole
}

void heapSort(int* a, int n)
{
    for (int i = n / 2 - 1; i >= 0; i--)    // build a max-heap bottom-up
    {
        siftDown(a, i, n);
    }
    for (int end = n - 1; end > 0; end--)   // pull the max off one at a time
    {
        swap(a[0], a[end]);                 // biggest goes to the back
        siftDown(a, 0, end);                // fix the heap on what is left
    }
}

/** Algorithm 6: Counting Sort (range-fitted, in place output)
    Efficiency Class: Theta(n + k) time, Theta(k) extra space, k = max - min + 1
    Improvements: find the actual min and max so the count array is only as
    big as the real range, and since the items are plain ints we write the
    values straight back from the counts (no separate output array needed) */
void countingSort(int* a, int n)
{
    if (n < 2)
    {
        return;     // nothing to sort
    }
    int minVal = a[0];      // smallest value seen
    int maxVal = a[0];      // biggest value seen
    for (int i = 1; i < n; i++)             // one pass to find the range
    {
        if (a[i] < minVal)
        {
            minVal = a[i];  // new min
        }
        else if (a[i] > maxVal)
        {
            maxVal = a[i];  // new max
        }
    }
    int k = maxVal - minVal + 1;            // how many different values are possible
    vector<int> count(k, 0);                // one counter per possible value
    for (int i = 0; i < n; i++)
    {
        count[a[i] - minVal]++;             // tally each value
    }
    int pos = 0;                            // where we write next in a
    for (int v = 0; v < k; v++)             // walk the counters in order
    {
        int c = count[v];                   // how many copies of this value
        while (c-- > 0)
        {
            a[pos++] = v + minVal;          // write them back out
        }
    }
}

//TESTING AND DISPLAY SUITE

typedef void (*SortFn)(int*, int);          // every sort has the same signature

// fills a vector with n random ints using a fixed seed so every algorithm sees the same data
void fillRandom(vector<int>& data, int n, unsigned seed)
{
    mt19937 gen(seed);                                  // fast, good quality generator
    uniform_int_distribution<int> dist(0, MAX_VALUE);   // values 0..MAX_VALUE
    data.resize(n);
    for (int i = 0; i < n; i++)
    {
        data[i] = dist(gen);    // random value
    }
}

// runs one algorithm on TRIALS random data sets of size n and returns the metrics
Metrics runTrials(const string& name, SortFn sortFn, int n)
{
    Metrics m;
    m.name = name;          // label for the table
    m.n = n;                // size we are testing
    m.correct = true;       // assume correct until a check fails
    double total = 0.0;     // running total of the times
    m.minMs = 1e18;         // start min really high
    m.maxMs = 0.0;          // start max at zero
    vector<int> data;       // array we sort
    vector<int> expected;   // reference answer
    for (int t = 0; t < TRIALS; t++)
    {
        fillRandom(data, n, 1000u * n + t);             // trial t's data (same for every algorithm)
        expected = data;                                // copy for the reference answer
        auto start = high_resolution_clock::now();      // start the clock
        sortFn(data.data(), n);                         // run the sort
        auto stop = high_resolution_clock::now();       // stop the clock
        double ms = duration<double, milli>(stop - start).count();   // elapsed ms
        total += ms;                                    // add to the total
        m.minMs = min(m.minMs, ms);                     // track fastest
        m.maxMs = max(m.maxMs, ms);                     // track slowest
        sort(expected.begin(), expected.end());         // trusted library answer
        if (data != expected)                           // same items, same order?
        {
            m.correct = false;                          // something went wrong
        }
    }
    m.avgMs = total / TRIALS;   // average over the trials
    return m;
}

// prints one row of the results table
void printRow(const Metrics& m)
{
    cout << left << setw(16) << m.name
         << right << setw(12) << m.n
         << setw(16) << fixed << setprecision(4) << m.avgMs
         << setw(14) << m.minMs
         << setw(14) << m.maxMs
         << setw(10) << (m.correct ? "yes" : "NO") << "\n";
}

int main()
{
    // sizes for the O(n^2) sorts (they get too slow past a few hundred thousand)
    vector<int> slowSizes = {100, 500, 1000, 2500, 5000, 10000, 25000, 50000, 100000, 200000};
    // sizes for the n log n and linear sorts
    vector<int> fastSizes = {100, 1000, 10000, 100000, 250000, 500000, 1000000,
                             2500000, 5000000, 10000000, 25000000, 50000000};

    struct Entry { string name; SortFn fn; bool slow; };   // algorithm + which size list
    vector<Entry> algorithms = {
        {"Selection", selectionSort, true},
        {"Insertion", insertionSort, true},
        {"Merge",     mergeSort,     false},
        {"Quick",     quickSort,     false},
        {"Heap",      heapSort,      false},
        {"Counting",  countingSort,  false}
    };

    ofstream csv("results.csv");                        // results for the graphs
    csv << "algorithm,n,avg_ms,min_ms,max_ms,correct\n";

    cout << "=====================================================================================\n";
    cout << "  SORTING EXPERIMENT  (" << TRIALS << " random data sets per n, values 0.." << MAX_VALUE << ")\n";
    cout << "=====================================================================================\n";

    for (const Entry& alg : algorithms)                 // every algorithm
    {
        cout << "\n===== " << alg.name << " Sort =====\n";
        cout << left << setw(16) << "Algorithm" << right << setw(12) << "n"
             << setw(16) << "avg (ms)" << setw(14) << "min (ms)"
             << setw(14) << "max (ms)" << setw(10) << "sorted" << "\n";
        const vector<int>& sizes = alg.slow ? slowSizes : fastSizes;   // pick the size list
        for (int n : sizes)                             // every size
        {
            Metrics m = runTrials(alg.name, alg.fn, n); // time it
            printRow(m);                                // show it
            csv << m.name << "," << m.n << "," << setprecision(6) << m.avgMs << ","
                << m.minMs << "," << m.maxMs << "," << (m.correct ? 1 : 0) << "\n";
            csv.flush();                                // save as we go
        }
    }

    cout << "\n=====================================================================================\n";
    cout << "  DONE - results written to results.csv\n";
    cout << "=====================================================================================\n";
    return 0;
}