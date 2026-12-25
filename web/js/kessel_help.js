document.addEventListener("DOMContentLoaded", () => {
  const search = document.getElementById("p14_search");
  const category = document.getElementById("p14_category");
  const results = document.getElementById("p14_results");
  const groups = results.querySelectorAll("tbody");

  function filterMessages() {
    const query = search.value.trim().toLowerCase();
    const code = query.match(/^(?:e\s*:\s*)?(\d{1,3})$/)?.[1].padStart(3, "0");
    let found = false;
    let showSpecial = false;
    let showDuplicate = false;
    for (const group of groups) {
      const selected = !category.value || group.dataset.group === category.value;
      const groupMatch = group.rows[0].textContent.toLowerCase().includes(query);
      let visible = false;
      for (let i = 1; i < group.rows.length; ++i) {
        const row = group.rows[i];
        const id = row.cells[0].textContent;
        const matches = code ? id === code || (code === "000" && id === "080")
          : groupMatch || row.cells[1].textContent.toLowerCase().includes(query);
        row.hidden = !selected || !matches;
        if (row.hidden) continue;
        visible = true;
        if (id === "080") showSpecial = true;
        if (id === "351") showDuplicate = true;
      }
      group.hidden = !visible;
      if (visible) found = true;
    }
    results.hidden = !found;
    document.getElementById("p14_empty").hidden = found;
    document.getElementById("p14_special").hidden = !showSpecial;
    document.getElementById("p14_duplicate").hidden = !showDuplicate;
  }

  function updateLanguage() {
    document.getElementById("p14_source").hash = document.documentElement.lang === "de" ? "page=2" : "page=6";
    filterMessages();
  }

  search.addEventListener("input", filterMessages);
  category.addEventListener("change", filterMessages);
  new MutationObserver(updateLanguage).observe(document.documentElement, {attributes: true, attributeFilter: ["lang"]});
  updateLanguage();
});
