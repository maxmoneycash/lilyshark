import React from "react";
import ReactDOM from "react-dom/client";
import { MapCard } from "./MapCard";
import "./mapcard.css";

const root = document.getElementById("root");
if (!root) throw new Error("Missing map card root");
ReactDOM.createRoot(root).render(
	<React.StrictMode>
		<MapCard />
	</React.StrictMode>,
);
