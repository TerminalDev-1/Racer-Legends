// Measures the parts of the screen that change size, so hud.css can put the
// next thing beside them instead of on top of them. It only runs when
// something really changes size.
export function fit() {
  const $ = (id) => document.getElementById(id),
    purse = document.querySelector(".purse"),
    over = $("over"),
    notice = $("notice"),
    alert = $("patrolAlert"),
    row = [$("corner"), $("meter")],
    panels = ["officer", "stranger", "roadside", "orderDesk"].map($),
    tall = (list) => Math.max(...list.map((e) => e.offsetHeight));
  const measure = () => {
    const set = (name, height) => document.body.style.setProperty(name, height + "px");
    set("--purse", purse.offsetHeight);
    set("--low", tall(panels) || tall(row)); // what stands on the controls
    set("--alert", alert.offsetHeight);
    set("--over", over.offsetTop + over.offsetHeight);
    set("--notice", notice.offsetHeight);
  };
  const watch = new ResizeObserver(measure);
  for (const e of [purse, over, notice, alert, ...row, ...panels]) watch.observe(e);
  addEventListener("resize", measure);
  measure();
}
