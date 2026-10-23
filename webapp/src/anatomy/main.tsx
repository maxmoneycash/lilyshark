import React from "react";
import ReactDOM from "react-dom/client";
import { Anatomy } from "./Anatomy";
import "./anatomy.css";

const root = document.getElementById("root");
if (!root) throw new Error("Missing anatomy root");
ReactDOM.createRoot(root).render(
	<React.StrictMode>
		<Anatomy />
	</React.StrictMode>,
);
