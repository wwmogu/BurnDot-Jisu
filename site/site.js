"use strict";

const player = document.getElementById("demo");
const scenes = document.querySelector(".scene-list");
const ad = document.querySelector(".ad-slot");
const claim = document.querySelector(".claim");

scenes.addEventListener("click", (event) => {
  const link = event.target.closest("a[data-seek]");
  if (!link || event.button !== 0 || event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) {
    return;
  }

  event.preventDefault();
  player.currentTime = Number(link.dataset.seek);
  player.focus();
  player.scrollIntoView({ block: "nearest" });
  player.play().catch(() => {
    // Native controls remain available when the browser requires another gesture.
  });
});

ad.addEventListener("toggle", () => {
  if (!ad.open) {
    claim.open = false;
  }
});

ad.addEventListener("keydown", (event) => {
  if (event.key !== "Escape" || !ad.open) {
    return;
  }

  const disclosure = claim.open ? claim : ad;
  disclosure.open = false;
  disclosure.querySelector("summary").focus();
});
