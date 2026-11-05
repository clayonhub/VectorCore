import React, { useState } from "react";
const points = [
  [55, 55],
  [212, 55],
  [55, 150],
  [135, 150],
  [212, 150],
  [295, 150],
  [55, 245],
  [102, 245],
  [155, 245],
  [212, 245],
  [260, 245],
  [295, 245],
  [365, 245],
];
const path = [0, 1, 4, 5, 11, 12];
export function Graph() {
  const [step, set] = useState(3);
  return (
    <article>
      <small>EDUCATIONAL SAMPLE ? FIXED PATH</small>
      <h2>Inside HNSW</h2>
      <svg
        viewBox="0 0 420 300"
        role="img"
        aria-label="Three graph layers, entry point and route to a candidate"
      >
        {[55, 150, 245].map((y, i) => (
          <text key={i} x="5" y={y + 5} fill="#59706a">
            L{2 - i}
          </text>
        ))}
        {[
          [0, 1],
          [0, 2],
          [1, 4],
          [2, 3],
          [3, 4],
          [4, 5],
          [4, 9],
          [5, 11],
          [6, 7],
          [7, 8],
          [8, 9],
          [9, 10],
          [10, 11],
          [11, 12],
          [6, 8],
          [9, 11],
        ].map(([a, b]) => (
          <line
            key={a + "-" + b}
            x1={points[a][0]}
            y1={points[a][1]}
            x2={points[b][0]}
            y2={points[b][1]}
            stroke={
              path.slice(0, step).includes(a) &&
              path.indexOf(b) === path.indexOf(a) + 1
                ? "#008367"
                : "#cfdbd8"
            }
            strokeWidth="3"
          />
        ))}
        {points.map(([x, y], i) => (
          <circle
            key={i}
            cx={x}
            cy={y}
            r={i === path[step] ? 13 : 8}
            fill={
              i === path[step]
                ? "#ff9859"
                : path.slice(0, step).includes(i)
                  ? "#07836d"
                  : "#a8c5bf"
            }
          />
        ))}
        <text x="40" y="25">
          Entry
        </text>
        <text x="312" y="285">
          Candidate
        </text>
      </svg>
      <label>
        Step {step + 1}/6
        <input
          type="range"
          min={0}
          max={5}
          value={step}
          onChange={(e) => set(+e.target.value)}
        />
      </label>
      <p>
        {
          [
            "Start at the highest layer.",
            "Follow a closer long-range link.",
            "Descend at the same vertex.",
            "Choose a better neighbor.",
            "Explore the dense base layer.",
            "Keep the nearest candidate.",
          ][step]
        }
      </p>
    </article>
  );
}
