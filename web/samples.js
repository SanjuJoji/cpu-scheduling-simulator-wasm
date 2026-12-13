/* Sample datasets shared by the dashboard. Each entry is a list of processes:
   [pid, arrival, burst, priority]. */
window.SAMPLE_DATASETS = [
  {
    id: "basic",
    name: "Basic mix",
    description: "Five processes, staggered arrivals.",
    processes: [
      [1, 0, 6, 2],
      [2, 1, 8, 0],
      [3, 2, 4, 3],
      [4, 4, 3, 1],
      [5, 6, 2, 4],
    ],
  },
  {
    id: "same-arrival",
    name: "Same arrival",
    description: "All start at time 0, so arrival order plays no role.",
    processes: [
      [1, 0, 10, 3],
      [2, 0, 4, 1],
      [3, 0, 7, 4],
      [4, 0, 2, 0],
      [5, 0, 5, 2],
    ],
  },
  {
    id: "idle-gaps",
    name: "Idle gaps",
    description: "Long gaps without work, to test idle CPU periods.",
    processes: [
      [1, 0, 2, 0],
      [2, 8, 3, 1],
      [3, 14, 4, 2],
      [4, 15, 1, 0],
    ],
  },
  {
    id: "priority-stress",
    name: "Priority stress",
    description: "Many arrivals, priorities spread from 0 to 5.",
    processes: [
      [1, 0, 7, 5],
      [2, 1, 3, 2],
      [3, 2, 5, 0],
      [4, 3, 2, 4],
      [5, 4, 6, 1],
      [6, 5, 4, 3],
    ],
  },
  {
    id: "many-short",
    name: "Many short jobs",
    description: "Eight short jobs, good for round robin.",
    processes: [
      [1, 0, 3, 1],
      [2, 0, 2, 2],
      [3, 1, 1, 0],
      [4, 1, 4, 3],
      [5, 2, 2, 1],
      [6, 3, 3, 2],
      [7, 4, 1, 0],
      [8, 5, 5, 4],
    ],
  },
];
