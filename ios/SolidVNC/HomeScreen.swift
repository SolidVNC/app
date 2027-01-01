// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import SwiftUI

/// The list of computers.
struct HomeScreen: View {
    @ObservedObject var model: AppModel
    @State private var edited: Computer?
    @State private var deleted: Computer?
    @State private var about = false

    var body: some View {
        VStack(spacing: 0) {
            HomeHeader(model: model, onAdd: { edited = newComputer }, onAbout: { about = true })
            ScrollView { list.padding(16) }
        }
        .sheet(item: $edited) { computer in
            ComputerForm(computer: computer) { model.save($0, oldName: computer.name) }
        }
        .sheet(isPresented: $about) { AboutView() }
        .alert("Delete \(deleted?.name ?? "") from your list?", isPresented: isSet($deleted), presenting: deleted) { computer in
            Button("Delete", role: .destructive) { model.remove(computer) }
            Button("Cancel", role: .cancel) {}
        }
    }

    /// The first values for a new computer. It has the address that the user typed, if nothing has this name.
    private var newComputer: Computer {
        Computer(address: model.computers.isEmpty ? model.words.trimmingCharacters(in: .whitespaces) : "")
    }

    /// The saved computers in their groups, and the last addresses.
    private var list: some View {
        let groups = Dictionary(grouping: model.computers, by: \.group).sorted { $0.key < $1.key }
        let searches = !model.words.trimmingCharacters(in: .whitespaces).isEmpty
        return VStack(alignment: .leading, spacing: 12) {
            if searches {
                LinkRow(image: "desktopcomputer", text: "Connect to \(model.target)") { model.connect(model.target) }
            } else if groups.isEmpty {
                EmptyList()
            }
            ForEach(groups, id: \.key) { group, computers in
                // One group without a name does not need a title.
                if groups.count > 1 || !group.isEmpty { title(group.isEmpty ? "No group" : group) }
                LazyVGrid(columns: [GridItem(.adaptive(minimum: 160), spacing: 12, alignment: .top)], spacing: 12) {
                    ForEach(computers) { computer in
                        ComputerCard(
                            computer: computer, picture: model.picture(computer.address),
                            onConnect: { model.connect(computer.name) },
                            onEdit: { edited = computer }, onDelete: { deleted = computer })
                    }
                }
            }
            if !searches, !model.recent.isEmpty {
                HStack {
                    title("Recent")
                    Spacer()
                    Button("Clear", action: model.clearRecent)
                }
                ForEach(model.recent, id: \.self) { address in
                    LinkRow(image: "clock", text: address) { model.connect(address) }
                }
            }
        }
    }

    /// The title of a group.
    private func title(_ text: String) -> some View {
        Text(text).font(.headline).padding(.top, 8).accessibilityAddTraits(.isHeader)
    }
}

/// The logo, the buttons and the search box. The colors are the same in the dark mode.
private struct HomeHeader: View {
    @ObservedObject var model: AppModel
    let onAdd: () -> Void
    let onAbout: () -> Void

    var body: some View {
        VStack(spacing: 12) {
            HStack(spacing: 20) {
                Image("Logo").resizable().scaledToFit().frame(height: 32).accessibilityLabel("SolidVNC")
                Spacer()
                Button(action: onAdd) { Image(systemName: "plus") }.accessibilityLabel("Add a computer")
                Button(action: onAbout) { Image(systemName: "info.circle") }.accessibilityLabel("About SolidVNC")
            }
            .font(.title2)
            HStack {
                Image(systemName: "magnifyingglass").foregroundColor(.secondary)
                TextField("Type an address, or search", text: $model.words)
                    .autocorrectionDisabled().textInputAutocapitalization(.never).keyboardType(.webSearch)
                    .submitLabel(.go)
                    .onSubmit { if !model.words.isEmpty { model.connect(model.target) } }
                if !model.words.isEmpty {
                    Button { model.words = "" } label: { Image(systemName: "xmark.circle.fill") }
                        .foregroundColor(.secondary).accessibilityLabel("Clear")
                }
            }
            .padding(12)
            .background(.white, in: RoundedRectangle(cornerRadius: 12))
        }
        .padding(.horizontal, 16).padding(.top, 8).padding(.bottom, 16)
        .foregroundColor(Brand.navy).tint(Brand.navy)
        .environment(\.colorScheme, .light)
        .background(Brand.paleBlue, ignoresSafeAreaEdges: [.top, .horizontal])
    }
}

/// One line that connects to an address.
private struct LinkRow: View {
    let image: String
    let text: String
    let onClick: () -> Void

    var body: some View {
        Button(action: onClick) {
            Label(text, systemImage: image).lineLimit(1).frame(maxWidth: .infinity, alignment: .leading)
                .contentShape(Rectangle())
        }
        .padding(.vertical, 8)
    }
}

/// The help for an empty list.
private struct EmptyList: View {
    var body: some View {
        VStack(spacing: 8) {
            Text("No saved computers").font(.title2)
            Text("Type the address of a computer above to connect to it, or add one to this list.")
            Text(AppData.addressExamples).font(.footnote)
        }
        .foregroundColor(.secondary).multilineTextAlignment(.center)
        .frame(maxWidth: .infinity).padding(24)
    }
}

/// One saved computer with its small picture.
private struct ComputerCard: View {
    let computer: Computer
    let picture: UIImage?
    let onConnect: () -> Void
    let onEdit: () -> Void
    let onDelete: () -> Void

    var body: some View {
        VStack(spacing: 0) {
            Button(action: onConnect) { content }.buttonStyle(.plain)
                .accessibilityElement(children: .ignore).accessibilityLabel(computer.name).accessibilityAddTraits(.isButton)
        }
        .overlay(alignment: .bottomTrailing) { menu }
        .background(Color(.secondarySystemBackground))
        .clipShape(RoundedRectangle(cornerRadius: 12))
    }

    private var content: some View {
        VStack(spacing: 0) {
            Brand.pictureBackground.aspectRatio(16 / 9, contentMode: .fit).overlay {
                if let picture {
                    Image(uiImage: picture).resizable().scaledToFill()
                } else {
                    Image(systemName: "desktopcomputer").font(.largeTitle).foregroundColor(.accentColor)
                }
            }
            .clipped()
            VStack(alignment: .leading) {
                Text(computer.name).bold()
                Text(computer.address).font(.footnote).foregroundColor(.secondary)
            }
            .lineLimit(1).frame(maxWidth: .infinity, alignment: .leading)
            .padding(EdgeInsets(top: 8, leading: 12, bottom: 8, trailing: 44))
        }
        .contentShape(Rectangle())
    }

    private var menu: some View {
        Menu {
            Button("Edit", action: onEdit)
            Button("Delete", role: .destructive, action: onDelete)
        } label: {
            Image(systemName: "ellipsis").frame(width: 44, height: 50).contentShape(Rectangle())
        }
        .accessibilityLabel("Options for \(computer.name)")
    }
}

/// The form to add or change a computer.
private struct ComputerForm: View {
    @State var computer: Computer

    /// Saves the computer, and returns an error or nil.
    let onSave: (Computer) -> String?
    @State private var error: String?
    @Environment(\.dismiss) private var dismiss
    private let isNew: Bool

    /// Make the form.
    /// - Parameters:
    ///   - computer: The first values. An empty name is for a new computer.
    ///   - onSave: Refer to the property.
    init(computer: Computer, onSave: @escaping (Computer) -> String?) {
        _computer = State(initialValue: computer)
        self.onSave = onSave
        isNew = computer.name.isEmpty
    }

    var body: some View {
        NavigationStack {
            Form {
                if let error { Text(error).foregroundColor(.red) }
                Section {
                    TextField("Address", text: $computer.address).keyboardType(.URL)
                        .autocorrectionDisabled().textInputAutocapitalization(.never)
                } footer: { Text(AppData.addressExamples) }
                Section {
                    TextField("Name (optional)", text: $computer.name)
                    TextField("Group (optional)", text: $computer.group)
                }
                Section {
                    option("View only", .viewOnly)
                    option("Share the clipboard text", .clipboard)
                    option("Play the sound of the computer", .sound)
                    option("Show moving pictures as video", .video)
                    option("Keep a small picture of the screen", .preview)
                    option("Require 256-bit encryption", .require256Bit)
                }
            }
            .navigationTitle(isNew ? "Add a computer" : "Edit the computer")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Save") {
                        error = onSave(computer)
                        if error == nil { dismiss() }
                    }
                    .disabled(computer.address.trimmingCharacters(in: .whitespaces).isEmpty)
                }
            }
        }
    }

    /// A switch for a setting.
    private func option(_ label: String, _ option: ComputerOptions) -> some View {
        Toggle(label, isOn: Binding { computer.options.contains(option) } set: { on in
            if on { computer.options.insert(option) } else { computer.options.remove(option) }
        })
    }
}

/// The version and the license notices.
private struct AboutView: View {
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        NavigationStack {
            List {
                Text("Version \(AppData.version)")
                NavigationLink("License notices") {
                    ScrollView { Text(AppData.notices).font(.footnote).padding() }
                }
            }
            .navigationTitle("About SolidVNC").navigationBarTitleDisplayMode(.inline)
            .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Close") { dismiss() } } }
        }
    }
}
