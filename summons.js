import { offences } from "./docket.js";

// A ticket is not the end of it: the court sends a date. Whoever turns up gets
// a hearing, and whoever does not has a warrant out, and then every police car
// that sees them gives chase.
export const NOTICE = 2, // hours on the clock between the ticket and the hearing
  DOORS = 2; // hours the court waits for somebody
// Minor enough to get a letter. For anything worse they come in person.
export const minor = (kind) => !!offences[kind]?.traffic;

export class Summons {
  // `book` is kept with the rest of the police record.
  constructor(police, emit = () => {}) {
    Object.assign(this, { police, emit });
  }
  get book() {
    return this.police.cases.book;
  }
  get due() {
    return this.book.hearing ?? null;
  }
  get open() {
    return !!this.due && this.due.hours <= 0;
  }
  get warrant() {
    return !!this.book.warrant;
  }
  // What somebody will have to answer for, in words.
  get charges() {
    return this.police.docket.charges.map(({ kind, times }) => offences[kind].name + (times > 1 ? " ×" + times : ""));
  }
  // `hours` is how much time has passed on the clock since the last call.
  update(hours) {
    const { police, book } = this;
    if (police.custody || police.unit || police.scene || police.wanted) return;
    if (!police.docket.count) {
      if (book.hearing) this.clear();
      return;
    }
    if (book.warrant) return;
    if (!book.hearing) {
      if (!police.docket.list.some((o) => minor(o.kind))) return;
      book.hearing = { hours: NOTICE };
      police.cases.save();
      this.emit("summoned", this);
      return;
    }
    const before = book.hearing.hours,
      now = (book.hearing.hours -= hours);
    if (Math.floor(before * 10) !== Math.floor(now * 10)) police.cases.save();
    if (before > 0 && now <= 0) this.emit("called", this);
    if (now > -DOORS) return;
    // Nobody came.
    book.hearing = null;
    book.warrant = true;
    police.docket.add("Failure to appear");
    this.emit("warrant", this);
  }
  clear() {
    const { book } = this;
    book.hearing = null;
    book.warrant = false;
    this.police.cases.save();
  }
}
