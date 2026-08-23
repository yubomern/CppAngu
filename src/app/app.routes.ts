import { Routes } from '@angular/router';
import { Appavatar } from '../appavatar/appavatar';
import { Threecolision } from './threecolision/threecolision';


export const routes: Routes = [
    {component: Appavatar, path: ''},
     {component: Threecolision, path: 'collision'},
    {path: '**', redirectTo: ''},

];
