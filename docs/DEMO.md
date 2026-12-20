# CSC241 demo walkthrough

Start with `hms --demo` (Windows: `.\hms.exe --demo`). All examples are fictional and cannot overwrite the normal save.

1. **Inheritance and polymorphism:** Main **5** displays patient 1 and doctor 1. Point to `showPeople()` in `src/main.cpp`. Both calls are through `Person&`, but their output differs because `display()` is virtual.
2. **Patient management:** Main **1**, then **2**, enter patient **1**. Show the medical record and prescription. Explain that the patient's vector owns the record. The doctor ID is checked by `HospitalSystem::addMedicalRecord` before the record is added. Back with **0**.
3. **Appointment validation:** Main **3**, then **1**. Try patient **1**, doctor **1**, `2099-12-10 10:15`. It conflicts with the sample booking at 10:00. Try `2099-12-10 10:30` to show that adjacent slots are allowed. Exit this menu with **0**.
4. **Billing:** Main **4**, then **3** shows the sample bill at PKR **2000.75**. Choose **2**, enter bill **1**, then choose **5** to show the dated payment history. Retry payment to show duplicate payments are rejected.
5. **Persistence:** For this separate step, run normal mode in an empty working directory (not demo mode), register a fictional patient, exit with **0**, then run again from the same directory. Search for patient ID **1**. This shows that `hms_data.txt` is loaded after restart.

### If asked why

- **Why separate `HospitalSystem` and the menu?** The menu reads and displays input. The model enforces rules, so tests can use the same rules without the menu.
- **Why use integer paisa?** PKR 0.10 plus 0.20 is 10 plus 20 paisa exactly. No binary decimal rounding is needed for the bill.
- **Why ID links rather than pointers?** Vector growth can move objects. A stored numeric ID stays the same, and the system looks it up when needed.
- **Why load into a separate object first?** A malformed file can throw before any valid in-memory data is replaced.
