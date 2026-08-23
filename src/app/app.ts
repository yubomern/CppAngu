import { Component, signal } from '@angular/core';
import { RouterOutlet } from '@angular/router';
import { Appavatar } from '../appavatar/appavatar';
import { Threecolision } from './threecolision/threecolision';


@Component({
  selector: 'app-root',
  imports: [RouterOutlet, Appavatar,Threecolision],
  templateUrl: './app.html',
  styleUrl: './app.scss'
})
export class App {
  protected readonly title = signal('my-angular-three-app');
}
