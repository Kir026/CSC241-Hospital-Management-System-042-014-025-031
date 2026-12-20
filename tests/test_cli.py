"""End-to-end test of the same executable used in the demo."""
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()

with tempfile.TemporaryDirectory() as folder:
    folder = pathlib.Path(folder)

    def run(*lines, args=("--console",), code=0):
        result = subprocess.run(
            [str(exe), *args], cwd=folder, input="\n".join(lines) + "\n",
            text=True, capture_output=True, timeout=5,
        )
        assert result.returncode == code, result.stdout + result.stderr
        return result.stdout + result.stderr

    result = run(
        "invalid", "1", "1", 'Case "A"', "x", "22", "0",
        "2", "1", "Doctor A", "General Medicine", "0",
        "3", "1", "1", "1", "2000-01-01 10:00",
        "1", "1", "1", "2099-12-10 10:00",
        "1", "1", "1", "2099-12-10 10:15",
        "3", "1", "2099-12-10 10:30", "0",
        "1", "5", "1", "1", "Example only", "None", "0",
        "4", "1", "1", "Sample service", "1500.50", "500.25",
        "2", "1", "2", "1", "0", "5", "7", "0"
    )
    for text in (
        "Invalid choice.", "Enter a whole number", "Choose a future slot.",
        "Appointment booked. ID: 1", "Doctor or patient already booked.",
        "Appointment rescheduled.", "Medical record saved.", "PKR 2000.75",
        "Payment recorded.", "Bill is already paid.", "Data saved.",
    ):
        assert text in result, text

    saved = folder / "hms_data.txt"
    original = saved.read_bytes()
    result = run("1", "2", "1", "0", "3", "4", "0", "4", "5", "0", "6", "0")
    for text in (
        "Data loaded", 'Case "A"', "Example only", "2099-12-10 10:30",
        "PKR 2000.75 | Paid", "Exported hms_summary.txt.",
    ):
        assert text in result, text
    assert saved.read_bytes() == original
    assert (folder / "hms_summary.txt").is_file()
    assert "Changes are not saved" in run("0", args=("--demo",))
    assert saved.read_bytes() == original
    assert "Data saved" in run("1", "1", "Unfinished patient")  # EOF mid-form
    assert saved.read_bytes() == original
    saved.write_text("HMS 1\nP 1 22 \"Broken fixture\"\n")
    before = saved.read_bytes()
    assert "existing data was not changed" in run("0", code=1)
    assert saved.read_bytes() == before

print("Console workflow, restart and corrupt-file tests passed.")
